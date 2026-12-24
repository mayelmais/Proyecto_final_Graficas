/*
 * camara.h
 * ---------------------------------------------------------------------------
 * Tres perspectivas de juego:
 *   1) Primera persona.
 *   2) Tercera persona trasera (clásica, siguiendo a Pac-Man).
 *   3) Tercera persona frontal-oblicua (muestra la boca del personaje).
 * La orientación de la cámara sigue la orientación cardinal de Pac-Man.
 * ---------------------------------------------------------------------------
 */
#ifndef CAMARA_H
#define CAMARA_H

#include "matematicas.h"

#define CAM_PRIMERA_PERSONA       0
#define CAM_TERCERA_TRASERA      1
#define CAM_TERCERA_FRONTAL      2
#define CAM_NUM_MODOS            3

typedef struct {
    Vec3 posicion;
    Vec3 frente;
    Vec3 arribaMundo;
    float yaw;                 /* orientación visual actual, en grados */
    float yawObjetivo;         /* orientación lógica solicitada */
    float pitch;
    float fovyActual;          /* FOV interpolado entre primera y tercera persona */
    Vec3 objetivoSuave;        /* punto al que mira la cámara */
    Vec3 ultimaPosicionJugador; /* detecta el reinicio del jugador */
    Vec3 posicionInicioTransicion;
    Vec3 objetivoInicioTransicion;
    float fovyInicioTransicion;
    float tiempoTransicion;
    int modo;
    int seguimientoInicializado;
    int transicionModo;
    int jugadorRegistrado;
} Camara;

void Camara_Iniciar(Camara *c, float yaw);
void Camara_ActualizarVectores(Camara *c);
void Camara_FijarOrientacion(Camara *c, int direccionX, int direccionZ);
void Camara_CambiarModo(Camara *c);
void Camara_FijarModo(Camara *c, int modo);
Vec3 Camara_FrentePlano(Camara *c);
Mat4 Camara_Seguir(Camara *c, Vec3 posJugador, float alturaOjos, float dt);
float Camara_ObtenerFovy(const Camara *c);

#endif
