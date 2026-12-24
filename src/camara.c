/*
 * camara.c
 * ---------------------------------------------------------------------------
 * Cámara con transiciones suaves:
 *   - La orientación visual persigue el rumbo lógico usando el ángulo más corto.
 *   - Los cambios entre primera, tercera trasera y tercera frontal interpolan
 *     posición y punto de enfoque en vez de teletransportar la cámara.
 *   - El FOV también se interpola para evitar un salto de perspectiva.
 *   - El seguimiento normal es ágil; solo se ralentiza al cambiar de modo.
 * ---------------------------------------------------------------------------
 */
#include <math.h>
#include "camara.h"

#define CAM_VELOCIDAD_GIRO        9.5f
#define CAM_VELOCIDAD_SEGUIR     18.0f
#define CAM_TOLERANCIA_ANGULO    0.20f
#define CAM_DURACION_TRANSICION  0.72f
#define CAM_ARCO_TRANSICION      0.72f

static float mezclarFloat(float a, float b, float t)
{
    return a + (b - a) * t;
}

static Vec3 mezclarVec3(Vec3 a, Vec3 b, float t)
{
    return v3_mezclar(a, b, t);
}

/* Devuelve la diferencia angular más corta en el intervalo [-180, 180]. */
static float diferenciaAngular(float desde, float hasta)
{
    float d = fmodf(hasta - desde + 540.0f, 360.0f) - 180.0f;
    return d;
}

static float distanciaCuadrada(Vec3 a, Vec3 b)
{
    Vec3 d = v3_resta(a, b);
    return v3_punto(d, d);
}

void Camara_Iniciar(Camara *c, float yaw)
{
    c->posicion = v3(0.0f, 0.0f, 0.0f);
    c->frente = v3(0.0f, 0.0f, -1.0f);
    c->arribaMundo = v3(0.0f, 1.0f, 0.0f);
    c->yaw = yaw;
    c->yawObjetivo = yaw;
    c->pitch = 0.0f;
    c->fovyActual = 72.0f;
    c->objetivoSuave = v3(0.0f, 0.0f, -1.0f);
    c->ultimaPosicionJugador = v3(0.0f, 0.0f, 0.0f);
    c->posicionInicioTransicion = v3(0.0f, 0.0f, 0.0f);
    c->objetivoInicioTransicion = v3(0.0f, 0.0f, -1.0f);
    c->fovyInicioTransicion = 72.0f;
    c->tiempoTransicion = 0.0f;
    c->modo = CAM_PRIMERA_PERSONA;
    c->seguimientoInicializado = 0;
    c->transicionModo = 0;
    c->jugadorRegistrado = 0;
    Camara_ActualizarVectores(c);
}

void Camara_ActualizarVectores(Camara *c)
{
    float y = radianes(c->yaw);
    float p = radianes(c->pitch);
    Vec3 f = v3(cosf(y) * cosf(p), sinf(p), sinf(y) * cosf(p));
    c->frente = v3_normalizar(f);
}

/* Cambia el rumbo objetivo; el rumbo visual se actualizará gradualmente
 * dentro de Camara_Seguir. */
void Camara_FijarOrientacion(Camara *c, int direccionX, int direccionZ)
{
    if (direccionX == 0 && direccionZ == 0) return;
    c->yawObjetivo = atan2f((float)direccionZ, (float)direccionX)
                     * 180.0f / PI_F;
    c->pitch = 0.0f;
}

void Camara_CambiarModo(Camara *c)
{
    Camara_FijarModo(c, (c->modo + 1) % CAM_NUM_MODOS);
}

void Camara_FijarModo(Camara *c, int modo)
{
    if (modo < 0 || modo >= CAM_NUM_MODOS || modo == c->modo) return;

    /* Guarda la pose actual como origen. El cambio se realizará con una curva
     * smoothstep y un pequeño arco vertical, no con un salto ni una órbita
     * brusca a través del personaje. */
    if (c->seguimientoInicializado) {
        c->posicionInicioTransicion = c->posicion;
        c->objetivoInicioTransicion = c->objetivoSuave;
        c->fovyInicioTransicion = c->fovyActual;
        c->tiempoTransicion = 0.0f;
        c->transicionModo = 1;
    } else {
        c->transicionModo = 0;
    }
    c->modo = modo;
}

Vec3 Camara_FrentePlano(Camara *c)
{
    float y = radianes(c->yaw);
    return v3(cosf(y), 0.0f, sinf(y));
}

Mat4 Camara_Seguir(Camara *c, Vec3 posJugador, float alturaOjos, float dt)
{
    Vec3 frente, derecha, posDeseada, objetivoDeseado;
    float errorYaw, alphaYaw, velocidadCamara, alphaCamara;
    float fovyDeseado;
    float t, eased;
    int recolocacion;

    /* Evita saltos enormes si la ventana se detiene momentáneamente. */
    if (dt < 0.0f) dt = 0.0f;
    if (dt > 0.05f) dt = 0.05f;

    /* Un salto grande de posición corresponde al reinicio después de perder vida.
     * La cámara se recoloca con el jugador para no recorrer lentamente el mapa
     * desde la posición anterior. */
    recolocacion = 0;
    if (c->jugadorRegistrado) {
        Vec3 desplazamiento = v3_resta(posJugador, c->ultimaPosicionJugador);
        if (distanciaCuadrada(desplazamiento, v3(0.0f, 0.0f, 0.0f)) > 9.0f)
            recolocacion = 1;
    }
    c->ultimaPosicionJugador = posJugador;
    c->jugadorRegistrado = 1;

    /* Interpolación angular por el camino más corto (incluye el cruce
     * de -180/180 grados sin dar una vuelta larga). */
    errorYaw = diferenciaAngular(c->yaw, c->yawObjetivo);
    alphaYaw = 1.0f - expf(-CAM_VELOCIDAD_GIRO * dt);
    c->yaw += errorYaw * alphaYaw;
    if (fabsf(errorYaw) < CAM_TOLERANCIA_ANGULO)
        c->yaw = c->yawObjetivo;

    frente = Camara_FrentePlano(c);
    derecha = v3_normalizar(v3_cruz(frente, c->arribaMundo));

    if (c->modo == CAM_PRIMERA_PERSONA) {
        posDeseada = v3(posJugador.x, alturaOjos, posJugador.z);
        objetivoDeseado = v3_suma(posDeseada, v3_escala(frente, 1.0f));
        objetivoDeseado.y += 0.02f;
        fovyDeseado = 72.0f;
    } else if (c->modo == CAM_TERCERA_TRASERA) {
        posDeseada = v3_suma(posJugador,
            v3_suma(v3_escala(frente, -3.25f),
                    v3_suma(v3_escala(derecha, 0.28f),
                            v3(0.0f, 2.10f, 0.0f))));
        objetivoDeseado = v3_suma(posJugador,
            v3_suma(v3_escala(frente, 1.15f), v3(0.0f, 0.25f, 0.0f)));
        fovyDeseado = 64.0f;
    } else {
        posDeseada = v3_suma(posJugador,
            v3_suma(v3_escala(frente, 2.65f),
                    v3_suma(v3_escala(derecha, 1.75f),
                            v3(0.0f, 2.20f, 0.0f))));
        objetivoDeseado = v3_suma(posJugador,
            v3_suma(v3_escala(frente, 0.42f), v3(0.0f, 0.32f, 0.0f)));
        fovyDeseado = 64.0f;
    }

    if (!c->seguimientoInicializado || recolocacion) {
        c->posicion = posDeseada;
        c->objetivoSuave = objetivoDeseado;
        c->fovyActual = fovyDeseado;
        c->seguimientoInicializado = 1;
        if (recolocacion) c->transicionModo = 0;
    } else if (c->transicionModo) {
        /* Curva smoothstep: empieza y termina con velocidad cero. El arco
         * vertical evita que la cámara corte directamente por el centro de
         * Pac-Man cuando se cambia de la vista trasera a la frontal. */
        c->tiempoTransicion += dt;
        t = c->tiempoTransicion / CAM_DURACION_TRANSICION;
        if (t < 0.0f) t = 0.0f;
        if (t > 1.0f) t = 1.0f;
        eased = t * t * (3.0f - 2.0f * t);

        c->posicion = mezclarVec3(c->posicionInicioTransicion,
                                  posDeseada, eased);
        c->posicion.y += sinf(PI_F * t) * CAM_ARCO_TRANSICION;
        c->objetivoSuave = mezclarVec3(c->objetivoInicioTransicion,
                                       objetivoDeseado, eased);
        c->fovyActual = mezclarFloat(c->fovyInicioTransicion,
                                     fovyDeseado, eased);

        if (t >= 1.0f) {
            c->posicion = posDeseada;
            c->objetivoSuave = objetivoDeseado;
            c->fovyActual = fovyDeseado;
            c->transicionModo = 0;
        }
    } else {
        /* En primera persona, una vez terminada la transición, la cámara
         * queda pegada a la cabeza. En las vistas externas usa seguimiento
         * amortiguado para no dar tirones con los cambios de casilla. */
        if (c->modo == CAM_PRIMERA_PERSONA) {
            c->posicion = posDeseada;
            c->objetivoSuave = objetivoDeseado;
        } else {
            velocidadCamara = CAM_VELOCIDAD_SEGUIR;
            alphaCamara = 1.0f - expf(-velocidadCamara * dt);
            c->posicion = mezclarVec3(c->posicion, posDeseada, alphaCamara);
            c->objetivoSuave = mezclarVec3(c->objetivoSuave,
                                           objetivoDeseado, alphaCamara);
        }
        /* El FOV solo cambia al seleccionar otro modo; normalmente ya está
         * en su valor de destino. Esta pequeña corrección evita residuos
         * numéricos después de completar una transición. */
        c->fovyActual = fovyDeseado;
    }

    Camara_ActualizarVectores(c);
    return m4_mirarA(c->posicion, c->objetivoSuave, c->arribaMundo);
}

float Camara_ObtenerFovy(const Camara *c)
{
    return c->fovyActual;
}
