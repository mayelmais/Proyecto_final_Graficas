/*
 * juego.c
 * ---------------------------------------------------------------------------
 * Lógica y renderizado de PacMan 3D.
 *
 * Mecánicas:
 *   - Movimiento continuo sobre una cuadrícula, siempre cardinal.
 *   - W/S/A/D y flechas interpretadas respecto al rumbo de Pac-Man.
 *   - Giros almacenados hasta el centro de una casilla.
 *   - Dos fantasmas con persecución BFS por los pasillos.
 *   - Puntos grandes de bonificación: valen más, pero no cambian las reglas.
 *   - Tres cámaras con transiciones visuales suaves.
 * ---------------------------------------------------------------------------
 */
#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include <limits.h>
#include "juego.h"
#include "shader.h"
#include "shaders_fuente.h"

#define ALTURA_OJOS             0.34f
#define RADIO_BOLITA            0.065f
#define RADIO_BOLITA_GRANDE      0.145f
#define DURACION_MORDIDA        0.22f
#define DURACION_INVULNERABLE   1.45f
#define TOLERANCIA_CENTRO       0.002f
#define ALTURA_FANTASMA         0.02f
#define DISTANCIA_CHOQUE        0.39f

/* Mapa de 15 x 15. Los bordes laterales de la fila central están cerrados:
 * ya no existe un túnel ni una conexión entre los extremos del tablero. */
#define FILAS_NIVEL_1 15
static const char *NIVEL_1[FILAS_NIVEL_1] = {
    "###############",
    "#o.....#.....o#",
    "#.####.#.####.#",
    "#.#.........#.#",
    "#.#.##.#.##.#.#",
    "#......#......#",
    "####.#...#.####",
    "#....#.P.#....#",
    "#.####.#.####.#",
    "#..G.......H..#",
    "#.#.##.#.##.#.#",
    "#.#....#....#.#",
    "#.####.#.####.#",
    "#o.....#.....o#",
    "###############"
};

/* -------------------------------------------------------------------------
 * Funciones auxiliares para la cuadrícula.
 * ------------------------------------------------------------------------- */
static int esPared(Juego *j, int fila, int columna)
{
    if (fila < 0 || fila >= j->filas ||
        columna < 0 || columna >= j->cols) {
        return 1;
    }
    return j->mapa[fila][columna] == '#';
}

static int celdaTransitable(Juego *j, int fila, int columna)
{
    return fila >= 0 && fila < j->filas &&
           columna >= 0 && columna < j->cols &&
           !esPared(j, fila, columna);
}

/* Obtiene una casilla vecina en una de las cuatro direcciones. Fuera del
 * tablero siempre se considera bloqueado; no existen portales ni atajos. */
static int obtenerVecino(Juego *j, int fila, int columna,
                         int dx, int dz, int *nf, int *nc)
{
    *nf = fila + dz;
    *nc = columna + dx;
    return celdaTransitable(j, *nf, *nc);
}

static int enCentroDeCasilla(float x, float z)
{
    return fabsf(x - roundf(x)) <= TOLERANCIA_CENTRO &&
           fabsf(z - roundf(z)) <= TOLERANCIA_CENTRO;
}

static int direccionOpuesta(int ax, int az, int bx, int bz)
{
    return (ax != 0 || az != 0) && ax == -bx && az == -bz;
}

static void actualizarOrientacionJugador(Juego *j)
{
    Camara_FijarOrientacion(&j->camara,
                            j->jugador.orientacionX,
                            j->jugador.orientacionZ);
}

static int direccionDisponible(Juego *j, float x, float z, int dx, int dz)
{
    int f = (int)roundf(z);
    int c = (int)roundf(x);
    int nf, nc;
    return obtenerVecino(j, f, c, dx, dz, &nf, &nc);
}

/* Avanza una entidad hacia un centro de casilla. La coordenada transversal
 * permanece fija, por lo que no se puede cortar una esquina o desplazarse
 * en diagonal. Devuelve 1 si pudo moverse. */
static int moverTramo(Juego *j, float *x, float *z,
                      int dx, int dz, float distancia)
{
    float nx = *x + (float)dx * distancia;
    float nz = *z + (float)dz * distancia;
    int fila = (int)roundf(nz);
    int col = (int)roundf(nx);

    if (!celdaTransitable(j, fila, col)) return 0;
    *x = nx;
    *z = nz;
    return 1;
}

/* -------------------------------------------------------------------------
 * Entrada relativa al personaje.
 *
 * La orientación de Pac-Man es el marco de referencia:
 *   W/arriba = frente; S/abajo = atrás; A/izquierda = lado izquierdo;
 *   D/derecha = lado derecho. Con frente norte (0,-1), derecha es (+1,0).
 * ------------------------------------------------------------------------- */
void Juego_SolicitarDireccionRelativa(Juego *j, int localX, int localZ)
{
    int fx, fz, derechaX, derechaZ;
    int dx, dz;

    if (j->estado != JUEGO_ACTIVO) return;
    if (abs(localX) + abs(localZ) != 1) return;

    /* Si ya hay un giro en espera, las siguientes teclas se interpretan
     * respecto a ese rumbo solicitado. Esto permite encadenar giros sin que
     * W/A/S/D se queden calculadas con una orientación antigua. */
    if (j->jugador.siguienteDireccionX != 0 ||
        j->jugador.siguienteDireccionZ != 0) {
        fx = j->jugador.siguienteDireccionX;
        fz = j->jugador.siguienteDireccionZ;
    } else {
        fx = j->jugador.orientacionX;
        fz = j->jugador.orientacionZ;
    }
    if (fx == 0 && fz == 0) {
        fx = 0;
        fz = -1;
    }

    derechaX = -fz;
    derechaZ = fx;

    /* localZ=-1 representa avanzar; localZ=+1 retroceder. */
    dx = localX * derechaX - localZ * fx;
    dz = localX * derechaZ - localZ * fz;

    j->jugador.siguienteDireccionX = dx;
    j->jugador.siguienteDireccionZ = dz;
}

static void aplicarDireccionJugador(Juego *j, int dx, int dz)
{
    Jugador *p = &j->jugador;
    p->direccionX = dx;
    p->direccionZ = dz;
    p->orientacionX = dx;
    p->orientacionZ = dz;
    actualizarOrientacionJugador(j);
}

/* Movimiento continuo por segmentos de centro a centro. La dirección actual
 * no se borra al soltar la tecla; solo se detiene ante una pared. Una nueva
 * dirección se guarda y se aplica en el siguiente centro donde sea válida. */
static void actualizarMovimientoJugador(Juego *j, float dt)
{
    Jugador *p = &j->jugador;
    float restante = p->velocidad * dt;
    float eje, siguienteCentro, distanciaCentro, tramo;
    int fila, columna, nf, nc;
    int iteraciones = 0;

    p->moviendose = 0;
    while (restante > 0.00001f && iteraciones++ < 12) {
        /* Las inversiones de sentido son inmediatas, como en el Pac-Man
         * clásico. Los giros perpendiculares esperan al centro del pasillo. */
        if (p->siguienteDireccionX != 0 || p->siguienteDireccionZ != 0) {
            int sx = p->siguienteDireccionX;
            int sz = p->siguienteDireccionZ;
            int opuesta = direccionOpuesta(p->direccionX, p->direccionZ, sx, sz);

            if (p->direccionX == 0 && p->direccionZ == 0) {
                if (enCentroDeCasilla(p->x, p->z) &&
                    direccionDisponible(j, p->x, p->z, sx, sz)) {
                    aplicarDireccionJugador(j, sx, sz);
                    p->siguienteDireccionX = 0;
                    p->siguienteDireccionZ = 0;
                }
            } else if (opuesta) {
                aplicarDireccionJugador(j, sx, sz);
                p->siguienteDireccionX = 0;
                p->siguienteDireccionZ = 0;
            } else if (enCentroDeCasilla(p->x, p->z)) {
                p->x = roundf(p->x);
                p->z = roundf(p->z);
                if (direccionDisponible(j, p->x, p->z, sx, sz)) {
                    aplicarDireccionJugador(j, sx, sz);
                    p->siguienteDireccionX = 0;
                    p->siguienteDireccionZ = 0;
                }
            }
        }

        if (p->direccionX == 0 && p->direccionZ == 0) break;

        /* En cada centro se comprueba que la siguiente casilla exista y
         * sea transitable. Los extremos del tablero son paredes normales. */
        if (enCentroDeCasilla(p->x, p->z)) {
            p->x = roundf(p->x);
            p->z = roundf(p->z);
            fila = (int)p->z;
            columna = (int)p->x;
            if (!obtenerVecino(j, fila, columna,
                               p->direccionX, p->direccionZ, &nf, &nc)) {
                p->direccionX = 0;
                p->direccionZ = 0;
                p->moviendose = 0;
                break;
            }
        }

        if (p->direccionX != 0) {
            eje = p->x;
            if (p->direccionX > 0) {
                siguienteCentro = floorf(eje + 0.0001f) + 1.0f;
            } else {
                siguienteCentro = ceilf(eje - 0.0001f) - 1.0f;
            }
            fila = (int)roundf(p->z);
            columna = (int)roundf(siguienteCentro);
            distanciaCentro = fabsf(siguienteCentro - eje);
        } else {
            eje = p->z;
            if (p->direccionZ > 0) {
                siguienteCentro = floorf(eje + 0.0001f) + 1.0f;
            } else {
                siguienteCentro = ceilf(eje - 0.0001f) - 1.0f;
            }
            fila = (int)roundf(siguienteCentro);
            columna = (int)roundf(p->x);
            distanciaCentro = fabsf(siguienteCentro - eje);
        }

        if (!celdaTransitable(j, fila, columna)) {
            /* Ya está alineado al pasillo. Se detiene justo en el último
             * centro transitable, sin empujar el modelo contra la pared. */
            if (enCentroDeCasilla(p->x, p->z)) {
                p->x = roundf(p->x);
                p->z = roundf(p->z);
            }
            p->direccionX = 0;
            p->direccionZ = 0;
            p->moviendose = 0;
            break;
        }

        if (restante < distanciaCentro) {
            tramo = restante;
        } else {
            tramo = distanciaCentro;
        }
        if (!moverTramo(j, &p->x, &p->z,
                        p->direccionX, p->direccionZ, tramo)) {
            p->direccionX = 0;
            p->direccionZ = 0;
            break;
        }
        restante -= tramo;
        p->moviendose = 1;

        if (tramo >= distanciaCentro - 0.00001f) {
            p->x = roundf(p->x);
            p->z = roundf(p->z);
        } else {
            break;
        }
    }
}

/* -------------------------------------------------------------------------
 * Persecución sencilla con BFS (búsqueda en anchura).
 * Cada casilla transitable es un nodo y cada paso arriba/abajo/izquierda/
 * derecha es una arista. Ambos fantasmas buscan la ruta más corta hasta
 * la casilla actual de Pac-Man; no atraviesan paredes.
 * ------------------------------------------------------------------------- */
static void calcularDistancias(Juego *j, int objetivoFila, int objetivoCol,
                               int distancias[MAX_FILAS][MAX_COLS])
{
    int cola[MAX_FILAS * MAX_COLS];
    int inicio = 0, fin = 0;
    int f, c, nf, nc, k, indice;
    const int dx[4] = { 0, -1, 0, 1 };
    const int dz[4] = { -1, 0, 1, 0 };

    for (f = 0; f < j->filas; f++) {
        for (c = 0; c < j->cols; c++) {
            distancias[f][c] = -1;
        }
    }

    if (!celdaTransitable(j, objetivoFila, objetivoCol)) return;

    distancias[objetivoFila][objetivoCol] = 0;
    cola[fin] = objetivoFila * MAX_COLS + objetivoCol;
    fin++;

    while (inicio < fin) {
        indice = cola[inicio];
        inicio++;
        f = indice / MAX_COLS;
        c = indice % MAX_COLS;

        for (k = 0; k < 4; k++) {
            if (!obtenerVecino(j, f, c, dx[k], dz[k], &nf, &nc))
                continue;
            if (distancias[nf][nc] != -1) continue;

            distancias[nf][nc] = distancias[f][c] + 1;
            cola[fin] = nf * MAX_COLS + nc;
            fin++;
        }
    }
}

/* En el centro de una casilla, el fantasma elige el vecino con menor
 * distancia BFS a Pac-Man. Si hay empate, prefiere no dar media vuelta. */
static void elegirDireccionFantasma(Juego *j, Fantasma *g)
{
    int distancias[MAX_FILAS][MAX_COLS];
    int objetivoFila = (int)roundf(j->jugador.z);
    int objetivoCol = (int)roundf(j->jugador.x);
    int fila = (int)roundf(g->z);
    int columna = (int)roundf(g->x);
    const int dx[4] = { 0, -1, 0, 1 };
    const int dz[4] = { -1, 0, 1, 0 };
    int mejorX = 0, mejorZ = 0;
    int mejorDistancia = INT_MAX;
    int mejorRetroceso = 1;
    int k, nf, nc, distancia, retroceso;

    calcularDistancias(j, objetivoFila, objetivoCol, distancias);

    for (k = 0; k < 4; k++) {
        if (!obtenerVecino(j, fila, columna, dx[k], dz[k], &nf, &nc))
            continue;
        distancia = distancias[nf][nc];
        if (distancia < 0) continue;

        retroceso = direccionOpuesta(g->direccionX, g->direccionZ,
                                     dx[k], dz[k]);
        if (distancia < mejorDistancia ||
            (distancia == mejorDistancia && retroceso < mejorRetroceso)) {
            mejorDistancia = distancia;
            mejorRetroceso = retroceso;
            mejorX = dx[k];
            mejorZ = dz[k];
        }
    }

    g->direccionX = mejorX;
    g->direccionZ = mejorZ;
}

static void actualizarFantasmas(Juego *j, float dt)
{
    int i, iteraciones, fila, columna, nf, nc;
    Fantasma *g;
    float restante, eje, siguienteCentro, distanciaCentro, tramo;

    for (i = 0; i < j->numFantasmas; i++) {
        g = &j->fantasmas[i];
        restante = g->velocidad * dt;
        iteraciones = 0;

        while (restante > 0.00001f && iteraciones++ < 12) {
            if (enCentroDeCasilla(g->x, g->z)) {
                g->x = roundf(g->x);
                g->z = roundf(g->z);
                fila = (int)g->z;
                columna = (int)g->x;
                elegirDireccionFantasma(j, g);
                if (g->direccionX == 0 && g->direccionZ == 0) break;

                if (!obtenerVecino(j, fila, columna,
                                   g->direccionX, g->direccionZ, &nf, &nc)) {
                    g->direccionX = 0;
                    g->direccionZ = 0;
                    break;
                }
            }

            if (g->direccionX != 0) {
                eje = g->x;
                if (g->direccionX > 0) {
                    siguienteCentro = floorf(eje + 0.0001f) + 1.0f;
                } else {
                    siguienteCentro = ceilf(eje - 0.0001f) - 1.0f;
                }
                fila = (int)roundf(g->z);
                columna = (int)roundf(siguienteCentro);
                distanciaCentro = fabsf(siguienteCentro - eje);
            } else if (g->direccionZ != 0) {
                eje = g->z;
                if (g->direccionZ > 0) {
                    siguienteCentro = floorf(eje + 0.0001f) + 1.0f;
                } else {
                    siguienteCentro = ceilf(eje - 0.0001f) - 1.0f;
                }
                fila = (int)roundf(siguienteCentro);
                columna = (int)roundf(g->x);
                distanciaCentro = fabsf(siguienteCentro - eje);
            } else {
                break;
            }

            if (!celdaTransitable(j, fila, columna)) {
                g->direccionX = 0;
                g->direccionZ = 0;
                break;
            }

            if (restante < distanciaCentro) {
                tramo = restante;
            } else {
                tramo = distanciaCentro;
            }
            if (!moverTramo(j, &g->x, &g->z,
                            g->direccionX, g->direccionZ, tramo)) {
                g->direccionX = 0;
                g->direccionZ = 0;
                break;
            }
            restante -= tramo;
            if (tramo >= distanciaCentro - 0.00001f) {
                g->x = roundf(g->x);
                g->z = roundf(g->z);
            } else {
                break;
            }
        }
    }
}

/* -------------------------------------------------------------------------
 * Colisiones entre Pac-Man y fantasmas. No hay túnel ni estado vulnerable:
 * cualquier contacto durante el juego resta una vida.
 * ------------------------------------------------------------------------- */
static float distanciaCuadradaJugadorFantasma(Juego *j, Fantasma *g)
{
    float dx = j->jugador.x - g->x;
    float dz = j->jugador.z - g->z;
    return dx * dx + dz * dz;
}

static void reiniciarTrasPerderVida(Juego *j)
{
    int i;
    Jugador *p = &j->jugador;

    p->x = p->inicioX;
    p->z = p->inicioZ;
    p->direccionX = 0;
    p->direccionZ = 0;
    p->siguienteDireccionX = 0;
    p->siguienteDireccionZ = 0;
    p->orientacionX = 0;
    p->orientacionZ = -1;
    actualizarOrientacionJugador(j);

    for (i = 0; i < j->numFantasmas; i++) {
        j->fantasmas[i].x = j->fantasmas[i].inicioX;
        j->fantasmas[i].z = j->fantasmas[i].inicioZ;
        j->fantasmas[i].direccionX = 0;
        j->fantasmas[i].direccionZ = 0;
    }
    j->temporizadorInvulnerable = DURACION_INVULNERABLE;
}

static void comprobarChoques(Juego *j)
{
    int i;
    Fantasma *g;

    if (j->estado != JUEGO_ACTIVO || j->temporizadorInvulnerable > 0.0f)
        return;

    for (i = 0; i < j->numFantasmas; i++) {
        g = &j->fantasmas[i];
        if (distanciaCuadradaJugadorFantasma(j, g) <
            DISTANCIA_CHOQUE * DISTANCIA_CHOQUE) {
            j->vidas--;
            j->tituloPendiente = 1;
            if (j->vidas <= 0) {
                j->estado = JUEGO_PERDIDO;
                j->jugador.direccionX = 0;
                j->jugador.direccionZ = 0;
            } else {
                reiniciarTrasPerderVida(j);
            }
            return;
        }
    }
}

/* -------------------------------------------------------------------------
 * Recolección de puntos y animación de mordida. Los puntos grandes solo
 * tienen mayor tamaño y dan una bonificación; no cambian a los fantasmas.
 * ------------------------------------------------------------------------- */
static void actualizarRecoleccion(Juego *j)
{
    int i;
    float dx, dz;
    Bolita *b;

    if (j->estado != JUEGO_ACTIVO) return;

    for (i = 0; i < j->numBolitas; i++) {
        b = &j->bolitas[i];
        if (b->estado != BOLITA_VIVA) continue;

        dx = j->jugador.x - b->x;
        dz = j->jugador.z - b->z;
        if (dx * dx + dz * dz < 0.32f * 0.32f) {
            b->estado = BOLITA_COMIENDOSE;
            b->t = 0.0f;
            j->temporizadorMordida = DURACION_MORDIDA;
        }
    }
}

static void actualizarAnimacionBolitas(Juego *j, float dt)
{
    int i;
    Bolita *b;
    for (i = 0; i < j->numBolitas; i++) {
        b = &j->bolitas[i];
        if (b->estado == BOLITA_COMIENDOSE) {
            b->t += dt;
            if (b->t >= DURACION_MORDIDA) {
                b->estado = BOLITA_COMIDA;
                if (b->grande) {
                    j->puntos += 50;
                } else {
                    j->puntos += 10;
                }
                j->bolitasRestantes--;
                j->tituloPendiente = 1;
            }
        }
    }
}

/* -------------------------------------------------------------------------
 * Inicialización y carga del mapa.
 * ------------------------------------------------------------------------- */
void Juego_Iniciar(Juego *j, int ancho, int alto)
{
    int i;
    j->ancho = ancho;
    j->alto = alto;
    j->deltaTiempo = 1.0f / 60.0f;
    for (i = 0; i < MAX_TECLAS; i++) {
        j->teclas[i] = 0;
        j->teclasProcesadas[i] = 0;
    }

    j->shaderEscena = Shader_Compilar(VERTICE_ESCENA, FRAGMENTO_ESCENA);
    j->shaderBoca = Shader_Compilar(VERTICE_BOCA, FRAGMENTO_BOCA);
    j->cubo = Malla_CrearCubo();
    j->esfera = Malla_CrearEsfera(28, 18);
    j->fantasma = Malla_CrearFantasma(36, 18);
    j->cuadro = Malla_CrearCuadroPantalla();

    Camara_Iniciar(&j->camara, -90.0f);
    Juego_CargarNivel(j);
}

void Juego_CargarNivel(Juego *j)
{
    int f, c;
    char ch;
    Bolita *b;
    Fantasma *g;

    j->filas = FILAS_NIVEL_1;
    j->cols = (int)strlen(NIVEL_1[0]);
    j->numBolitas = 0;
    j->numFantasmas = 0;
    j->puntos = 0;
    j->vidas = 3;
    j->tiempo = 0.0f;
    j->aperturaBoca = 0.0f;
    j->temporizadorMordida = 0.0f;
    j->temporizadorInvulnerable = 0.0f;
    j->estado = JUEGO_ACTIVO;

    j->jugador.radio = 0.25f;
    j->jugador.velocidad = 2.65f;
    j->jugador.moviendose = 0;
    j->jugador.direccionX = 0;
    j->jugador.direccionZ = 0;
    j->jugador.siguienteDireccionX = 0;
    j->jugador.siguienteDireccionZ = 0;
    j->jugador.orientacionX = 0;
    j->jugador.orientacionZ = -1;
    j->jugador.inicioX = 7.0f;
    j->jugador.inicioZ = 7.0f;

    for (f = 0; f < j->filas; f++) {
        strcpy(j->mapa[f], NIVEL_1[f]);
        for (c = 0; c < j->cols; c++) {
            ch = j->mapa[f][c];
            if (ch == '.' || ch == 'o') {
                b = &j->bolitas[j->numBolitas];
                j->numBolitas++;
                b->x = (float)c;
                b->z = (float)f;
                b->estado = BOLITA_VIVA;
                if (ch == 'o') {
                    b->grande = 1;
                } else {
                    b->grande = 0;
                }
                b->t = 0.0f;
            } else if (ch == 'P') {
                j->jugador.x = (float)c;
                j->jugador.z = (float)f;
                j->jugador.inicioX = (float)c;
                j->jugador.inicioZ = (float)f;
            } else if (ch == 'G' || ch == 'H') {
                if (j->numFantasmas < MAX_FANTASMAS) {
                    g = &j->fantasmas[j->numFantasmas];
                    g->x = (float)c;
                    g->z = (float)f;
                    g->inicioX = (float)c;
                    g->inicioZ = (float)f;
                    g->direccionX = 0;
                    g->direccionZ = 0;
                    /* G: rojo y más rápido; H: cian y más lento. */
                    if (ch == 'G') {
                        g->velocidad = 1.90f;
                        g->color = v3(0.94f, 0.16f, 0.20f);
                    } else {
                        g->velocidad = 1.72f;
                        g->color = v3(0.12f, 0.88f, 0.92f);
                    }
                    j->numFantasmas++;
                }
            }
        }
    }

    j->bolitasRestantes = j->numBolitas;
    Camara_FijarOrientacion(&j->camara,
                            j->jugador.orientacionX,
                            j->jugador.orientacionZ);
    j->tituloPendiente = 1;
}

/* -------------------------------------------------------------------------
 * Entrada de teclado y selección de perspectivas.
 * ------------------------------------------------------------------------- */
void Juego_ProcesarEntrada(Juego *j, float dt)
{
    if (j->teclas[GLFW_KEY_C] && !j->teclasProcesadas[GLFW_KEY_C]) {
        Camara_CambiarModo(&j->camara);
        j->teclasProcesadas[GLFW_KEY_C] = 1;
        j->tituloPendiente = 1;
    }

    if (j->teclas[GLFW_KEY_1] && !j->teclasProcesadas[GLFW_KEY_1]) {
        Camara_FijarModo(&j->camara, CAM_PRIMERA_PERSONA);
        j->teclasProcesadas[GLFW_KEY_1] = 1;
        j->tituloPendiente = 1;
    }
    if (j->teclas[GLFW_KEY_2] && !j->teclasProcesadas[GLFW_KEY_2]) {
        Camara_FijarModo(&j->camara, CAM_TERCERA_TRASERA);
        j->teclasProcesadas[GLFW_KEY_2] = 1;
        j->tituloPendiente = 1;
    }
    if (j->teclas[GLFW_KEY_3] && !j->teclasProcesadas[GLFW_KEY_3]) {
        Camara_FijarModo(&j->camara, CAM_TERCERA_FRONTAL);
        j->teclasProcesadas[GLFW_KEY_3] = 1;
        j->tituloPendiente = 1;
    }

    if (j->estado == JUEGO_GANADO || j->estado == JUEGO_PERDIDO) {
        j->jugador.moviendose = 0;
        if (j->teclas[GLFW_KEY_ENTER] &&
            !j->teclasProcesadas[GLFW_KEY_ENTER]) {
            j->teclasProcesadas[GLFW_KEY_ENTER] = 1;
            Juego_CargarNivel(j);
        }
        return;
    }

    actualizarMovimientoJugador(j, dt);
}

/* -------------------------------------------------------------------------
 * Actualización general: timers, puntos, IA, choques y boca.
 * ------------------------------------------------------------------------- */
void Juego_Actualizar(Juego *j, float dt)
{
    float apertura;

    if (dt < 0.0f) dt = 0.0f;
    if (dt > 0.05f) dt = 0.05f;
    j->deltaTiempo = dt;
    j->tiempo += dt;

    if (j->temporizadorInvulnerable > 0.0f) {
        j->temporizadorInvulnerable -= dt;
        if (j->temporizadorInvulnerable < 0.0f)
            j->temporizadorInvulnerable = 0.0f;
    }
    if (j->estado == JUEGO_ACTIVO) {
        /* Primero se recogen los puntos; luego avanzan fantasmas y colisiones. */
        actualizarRecoleccion(j);
        actualizarFantasmas(j, dt);
        comprobarChoques(j);
    }

    actualizarAnimacionBolitas(j, dt);

    if (j->jugador.moviendose) {
        apertura = 0.5f + 0.5f * sinf(j->tiempo * 13.0f);
    } else {
        apertura = 0.12f;
    }
    if (j->temporizadorMordida > 0.0f) {
        j->temporizadorMordida -= dt;
        apertura = mayor(apertura, 0.70f);
    }
    j->aperturaBoca = limitar(apertura, 0.0f, 1.0f);

    if (j->estado == JUEGO_ACTIVO && j->bolitasRestantes <= 0) {
        j->estado = JUEGO_GANADO;
        j->tituloPendiente = 1;
    }
}

/* -------------------------------------------------------------------------
 * Renderizado.
 * ------------------------------------------------------------------------- */
static void dibujarObjeto(Juego *j, Malla *m, Mat4 modelo,
                          Vec3 color, float emision, float boca)
{
    Shader_SetMat4(j->shaderEscena, "modelo", &modelo);
    Shader_SetVec3(j->shaderEscena, "uColor", color);
    Shader_SetFloat(j->shaderEscena, "uEmision", emision);
    Shader_SetFloat(j->shaderEscena, "uBoca", boca);
    Malla_Dibujar(m);
}

static Mat4 modeloEsfera(Vec3 posicion, Vec3 escala)
{
    return m4_multiplicar(m4_trasladar(posicion), m4_escalar(escala));
}

static void dibujarFantasma(Juego *j, Fantasma *g)
{
    Vec3 frente, derecha, centro, ojo, pupila;
    Mat4 modelo, rotacion;
    float angulo;
    int lado;

    frente = v3((float)g->direccionX, 0.0f, (float)g->direccionZ);
    if (v3_longitud(frente) < 0.5f)
        frente = v3(0.0f, 0.0f, 1.0f);
    derecha = v3(-frente.z, 0.0f, frente.x);

    /* El cuerpo usa una sola malla compartida por ambos fantasmas. */
    angulo = atan2f(frente.x, frente.z);
    rotacion = m4_rotarY(angulo);
    centro = v3(g->x, ALTURA_FANTASMA, g->z);
    modelo = m4_trasladar(centro);
    modelo = m4_multiplicar(modelo,
              m4_multiplicar(rotacion, m4_escalar(v3(0.34f, 0.68f, 0.29f))));
    dibujarObjeto(j, &j->fantasma, modelo, g->color, 0.10f, 0.0f);

    /* Dos ojos blancos y dos pupilas oscuras bastan para darles expresión. */
    centro = v3(g->x, ALTURA_FANTASMA + 0.49f, g->z);
    for (lado = -1; lado <= 1; lado += 2) {
        ojo = v3_suma(centro,
              v3_suma(v3_escala(frente, 0.225f),
                      v3_escala(derecha, (float)lado * 0.085f)));
        modelo = m4_trasladar(ojo);
        modelo = m4_multiplicar(modelo,
                  m4_multiplicar(rotacion, m4_escalar(v3(0.068f, 0.092f, 0.052f))));
        dibujarObjeto(j, &j->esfera, modelo,
                      v3(0.98f, 0.99f, 1.0f), 0.04f, 0.0f);

        pupila = v3_suma(ojo, v3_escala(frente, 0.045f));
        modelo = m4_trasladar(pupila);
        modelo = m4_multiplicar(modelo,
                  m4_multiplicar(rotacion, m4_escalar(v3(0.030f, 0.045f, 0.026f))));
        dibujarObjeto(j, &j->esfera, modelo,
                      v3(0.015f, 0.035f, 0.13f), 0.02f, 0.0f);
    }
}

void Juego_Dibujar(Juego *j)
{
    Vec3 posicionJugador, centro, posicionBoca, posicion, colorBolita;
    Mat4 vista, proyeccion, modelo, rotacion;
    float aspecto, radio, y, brillo, progreso, anguloPacman, aberturaShader;
    float distanciaCamaraJugador;
    int mostrarModeloJugador, mostrarBocaPrimeraPersona;
    int f, c, i;
    Bolita *b;

    posicionJugador = v3(j->jugador.x, 0.0f, j->jugador.z);
    vista = Camara_Seguir(&j->camara, posicionJugador,
                          ALTURA_OJOS, j->deltaTiempo);

    aspecto = 1.0f;
    if (j->alto > 0) {
        aspecto = (float)j->ancho / (float)j->alto;
    }
    proyeccion = m4_perspectiva(
        radianes(Camara_ObtenerFovy(&j->camara)), aspecto, 0.05f, 100.0f);

    /* Durante el cambio entre primera y tercera persona, la cámara se aleja
     * o se acerca gradualmente. La distancia evita mostrar el modelo mientras
     * el ojo de la cámara todavía está dentro de Pac-Man. */
    {
        Vec3 centroCabeza = v3(j->jugador.x, ALTURA_OJOS, j->jugador.z);
        Vec3 diferenciaCamara = v3_resta(j->camara.posicion, centroCabeza);
        distanciaCamaraJugador = v3_longitud(diferenciaCamara);
    }
    mostrarModeloJugador = distanciaCamaraJugador > 0.95f;
    mostrarBocaPrimeraPersona = distanciaCamaraJugador < 0.78f;

    Shader_Usar(j->shaderEscena);
    Shader_SetMat4(j->shaderEscena, "vista", &vista);
    Shader_SetMat4(j->shaderEscena, "proyeccion", &proyeccion);
    Shader_SetVec3(j->shaderEscena, "uVistaPos", j->camara.posicion);
    Shader_SetVec3(j->shaderEscena, "uLuzPos",
                   v3(j->jugador.x, 1.15f, j->jugador.z));
    Shader_SetVec3(j->shaderEscena, "uColorNiebla", v3(0.01f, 0.015f, 0.045f));

    /* Piso completo. */
    centro = v3((j->cols - 1) * 0.5f, -0.015f, (j->filas - 1) * 0.5f);
    modelo = modeloEsfera(centro, v3((float)j->cols, 0.03f, (float)j->filas));
    dibujarObjeto(j, &j->cubo, modelo, v3(0.045f, 0.055f, 0.12f), 0.0f, 0.0f);

    /* Paredes del laberinto. */
    for (f = 0; f < j->filas; f++) {
        for (c = 0; c < j->cols; c++) {
            if (j->mapa[f][c] == '#') {
                modelo = m4_trasladar(v3((float)c, 0.50f, (float)f));
                dibujarObjeto(j, &j->cubo, modelo,
                              v3(0.075f, 0.19f, 0.92f), 0.10f, 0.0f);
            }
        }
    }

    /* Punto de destino de la animación de recolección, delante de la boca. */
    posicionBoca = v3(j->jugador.x, ALTURA_OJOS, j->jugador.z);
    posicionBoca = v3_suma(posicionBoca,
        v3((float)j->jugador.orientacionX * j->jugador.radio * 0.62f,
           0.0f,
           (float)j->jugador.orientacionZ * j->jugador.radio * 0.62f));

    /* Puntos normales y puntos grandes de bonificación. */
    for (i = 0; i < j->numBolitas; i++) {
        b = &j->bolitas[i];
        if (b->estado == BOLITA_COMIDA) continue;

        if (b->grande) {
            radio = RADIO_BOLITA_GRANDE;
            brillo = 0.75f + 0.65f * sinf(j->tiempo * 5.5f + b->x + b->z);
            colorBolita = v3(1.0f, 0.82f, 0.18f);
        } else {
            radio = RADIO_BOLITA;
            brillo = 0.12f;
            colorBolita = v3(1.0f, 0.90f, 0.78f);
        }

        y = 0.22f + 0.025f * sinf(j->tiempo * 3.0f + b->x + b->z);
        posicion = v3(b->x, y, b->z);
        if (b->estado == BOLITA_COMIENDOSE) {
            progreso = limitar(b->t / (DURACION_MORDIDA * 0.75f), 0.0f, 1.0f);
            posicion = v3_mezclar(posicion, posicionBoca, progreso);
            radio *= (1.0f - 0.70f * progreso);
        }
        modelo = modeloEsfera(posicion, v3(radio, radio, radio));
        dibujarObjeto(j, &j->esfera, modelo,
                      colorBolita,
                      brillo, 0.0f);
    }

    /* Fantasmas: cada uno conserva su color durante toda la partida. */
    for (i = 0; i < j->numFantasmas; i++)
        dibujarFantasma(j, &j->fantasmas[i]);

    /* Pac-Man solo se dibuja desde las cámaras externas. Su boca está
     * definida en el eje local +X y la rotación la alinea con su orientación. */
    if (mostrarModeloJugador &&
        (j->temporizadorInvulnerable <= 0.0f ||
         ((int)(j->tiempo * 12.0f) % 2 == 0))) {
        radio = j->jugador.radio;
        /* El modelo 3D comparte el yaw visual suavizado de la cámara, no la
         * dirección lógica instantánea. Así el giro del personaje no chasquea. */
        anguloPacman = -radianes(j->camara.yaw);
        rotacion = m4_rotarY(anguloPacman);
        modelo = m4_trasladar(v3(j->jugador.x, ALTURA_OJOS, j->jugador.z));
        modelo = m4_multiplicar(modelo,
                  m4_multiplicar(rotacion, m4_escalar(v3(radio, radio, radio))));
        aberturaShader = 0.025f + 0.60f * j->aperturaBoca;
        dibujarObjeto(j, &j->esfera, modelo,
                      v3(1.0f, 0.84f, 0.0f), 0.13f, aberturaShader);
    }

    /* En primera persona, las dos mandíbulas amarillas aparecen en pantalla. */
    if (mostrarBocaPrimeraPersona) {
        glDisable(GL_DEPTH_TEST);
        Shader_Usar(j->shaderBoca);
        Shader_SetFloat(j->shaderBoca, "uCierre", 1.0f - j->aperturaBoca);
        Malla_Dibujar(&j->cuadro);
        glEnable(GL_DEPTH_TEST);
    }

}

void Juego_Liberar(Juego *j)
{
    Malla_Liberar(&j->cubo);
    Malla_Liberar(&j->esfera);
    Malla_Liberar(&j->fantasma);
    Malla_Liberar(&j->cuadro);
    if (j->shaderEscena != 0) glDeleteProgram(j->shaderEscena);
    if (j->shaderBoca != 0) glDeleteProgram(j->shaderBoca);
}
