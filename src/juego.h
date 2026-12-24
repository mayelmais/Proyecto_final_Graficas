/*
 * juego.h
 * ---------------------------------------------------------------------------
 * Datos y funciones principales de PacMan 3D.
 * El proyecto está escrito en C: las estructuras agrupan el estado y las
 * funciones reciben un apuntador a Juego para consultar/modificarlo.
 * ---------------------------------------------------------------------------
 */
#ifndef JUEGO_H
#define JUEGO_H

#include "camara.h"
#include "malla.h"

#define MAX_FILAS       32
#define MAX_COLS        32
#define MAX_BOLITAS     (MAX_FILAS * MAX_COLS)
#define MAX_TECLAS      1024
#define MAX_FANTASMAS   2

#define JUEGO_ACTIVO    0
#define JUEGO_GANADO    1
#define JUEGO_PERDIDO   2

#define BOLITA_COMIDA       0
#define BOLITA_VIVA         1
#define BOLITA_COMIENDOSE   2


typedef struct {
    float x;
    float z;
    float radio;
    float velocidad;
    int moviendose;

    /* Dirección de movimiento sobre la cuadrícula (un solo eje). */
    int direccionX;
    int direccionZ;

    /* Dirección solicitada, almacenada hasta el siguiente centro válido. */
    int siguienteDireccionX;
    int siguienteDireccionZ;

    /* Hacia dónde mira Pac-Man, incluso cuando está detenido. */
    int orientacionX;
    int orientacionZ;

    float inicioX;
    float inicioZ;
} Jugador;

typedef struct {
    float x;
    float z;
    int estado;
    int grande;       /* 1 = punto grande de bonificacion; 0 = punto normal. */
    float t;
} Bolita;

typedef struct {
    float x;
    float z;
    float inicioX;
    float inicioZ;
    float velocidad;
    int direccionX;
    int direccionZ;
    Vec3 color;
} Fantasma;

typedef struct {
    int estado;
    int ancho;
    int alto;

    int teclas[MAX_TECLAS];
    int teclasProcesadas[MAX_TECLAS];

    /* '#': pared; '.': punto normal; 'o': punto grande; 'P': jugador;
     * 'G'/'H': fantasmas; espacio: pasillo. */
    char mapa[MAX_FILAS][MAX_COLS + 1];
    int filas;
    int cols;

    Jugador jugador;
    Camara camara;

    Bolita bolitas[MAX_BOLITAS];
    int numBolitas;
    int bolitasRestantes;
    int puntos;

    Fantasma fantasmas[MAX_FANTASMAS];
    int numFantasmas;
    int vidas;
    float temporizadorInvulnerable;

    float tiempo;
    float deltaTiempo;            /* dt del frame, usado por las transiciones visuales. */
    float aperturaBoca;          /* 0 = cerrada, 1 = abierta. */
    float temporizadorMordida;
    int tituloPendiente;

    unsigned int shaderEscena;
    unsigned int shaderBoca;
    Malla cubo;
    Malla esfera;
    Malla fantasma;
    Malla cuadro;
} Juego;

void Juego_Iniciar(Juego *j, int ancho, int alto);
void Juego_CargarNivel(Juego *j);

/* Recibe una dirección RELATIVA a la orientación de Pac-Man:
 * localX=-1 izquierda, +1 derecha; localZ=-1 adelante, +1 atrás. */
void Juego_SolicitarDireccionRelativa(Juego *j, int localX, int localZ);
void Juego_ProcesarEntrada(Juego *j, float dt);
void Juego_Actualizar(Juego *j, float dt);
void Juego_Dibujar(Juego *j);
void Juego_Liberar(Juego *j);

#endif
