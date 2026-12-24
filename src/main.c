/*
 * main.c - PacMan 3D en C + OpenGL 3.3.
 *
 * Controles relativos a la orientación del propio Pac-Man:
 *   W / Flecha arriba    : adelante (hacia donde mira Pac-Man)
 *   S / Flecha abajo     : atrás
 *   A / Flecha izquierda : girar a la izquierda
 *   D / Flecha derecha   : girar a la derecha
 *   C                    : recorrer las tres perspectivas
 *   1 / 2 / 3            : seleccionar una perspectiva directamente
 *   Enter                : reiniciar después de ganar o perder
 *   Esc                  : salir
 *
 * Los giros se almacenan hasta el centro de una casilla. Soltar una tecla
 * no detiene a Pac-Man: continúa hasta una pared o hasta recibir otro giro.
 */
#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <stdio.h>
#include "juego.h"

#define ANCHO_INICIAL  1200
#define ALTO_INICIAL   800

Juego juego;

void callbackTeclado(GLFWwindow *ventana, int tecla,
                     int scancode, int accion, int mods)
{
    if (tecla == GLFW_KEY_ESCAPE && accion == GLFW_PRESS) {
        glfwSetWindowShouldClose(ventana, 1);
    }

    if (accion != GLFW_PRESS) {
        if (tecla >= 0 && tecla < MAX_TECLAS && accion == GLFW_RELEASE) {
            juego.teclas[tecla] = 0;
            juego.teclasProcesadas[tecla] = 0;
        }
        return;
    }

    if (tecla >= 0 && tecla < MAX_TECLAS) {
        juego.teclas[tecla] = 1;
    }

    /* Las teclas de movimiento son locales al rumbo de Pac-Man, no a los
     * puntos cardinales absolutos del tablero. */
    if (tecla == GLFW_KEY_W || tecla == GLFW_KEY_UP) {
        Juego_SolicitarDireccionRelativa(&juego, 0, -1);
    } else if (tecla == GLFW_KEY_S || tecla == GLFW_KEY_DOWN) {
        Juego_SolicitarDireccionRelativa(&juego, 0, 1);
    } else if (tecla == GLFW_KEY_A || tecla == GLFW_KEY_LEFT) {
        Juego_SolicitarDireccionRelativa(&juego, -1, 0);
    } else if (tecla == GLFW_KEY_D || tecla == GLFW_KEY_RIGHT) {
        Juego_SolicitarDireccionRelativa(&juego, 1, 0);
    }
}

void callbackTamano(GLFWwindow *ventana, int ancho, int alto)
{
    glViewport(0, 0, ancho, alto);
    juego.ancho = ancho;
    juego.alto = alto;
}

static const char *nombreCamara(int modo)
{
    if (modo == CAM_PRIMERA_PERSONA) return "Primera persona";
    if (modo == CAM_TERCERA_TRASERA) return "Tercera persona trasera";
    return "Tercera persona frontal";
}

void actualizarTitulo(GLFWwindow *ventana)
{
    char titulo[260];

    if (juego.estado == JUEGO_GANADO) {
        sprintf(titulo, "PacMan 3D | GANASTE | Puntos: %d | Enter = reiniciar",
                juego.puntos);
    } else if (juego.estado == JUEGO_PERDIDO) {
        sprintf(titulo, "PacMan 3D | GAME OVER | Puntos: %d | Enter = reiniciar",
                juego.puntos);
    } else {
        sprintf(titulo,
                "PacMan 3D | Puntos: %d | Bolitas: %d | Vidas: %d | %s | C cambia camara",
                juego.puntos, juego.bolitasRestantes, juego.vidas,
                nombreCamara(juego.camara.modo));
    }
    glfwSetWindowTitle(ventana, titulo);
    juego.tituloPendiente = 0;
}

int main(void)
{
    GLFWwindow *ventana;
    int anchoFB, altoFB;
    float ultimoCuadro, ahora, dt;

    if (!glfwInit()) {
        printf("No se pudo iniciar GLFW\n");
        return -1;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    ventana = glfwCreateWindow(ANCHO_INICIAL, ALTO_INICIAL,
                               "PacMan 3D", NULL, NULL);
    if (ventana == NULL) {
        printf("No se pudo crear la ventana (se requiere OpenGL 3.3)\n");
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(ventana);
    glfwSwapInterval(1);

    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        printf("No se pudo iniciar GLAD\n");
        glfwDestroyWindow(ventana);
        glfwTerminate();
        return -1;
    }

    glfwSetKeyCallback(ventana, callbackTeclado);
    glfwSetFramebufferSizeCallback(ventana, callbackTamano);
    glfwSetInputMode(ventana, GLFW_CURSOR, GLFW_CURSOR_NORMAL);

    glfwGetFramebufferSize(ventana, &anchoFB, &altoFB);
    glViewport(0, 0, anchoFB, altoFB);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    Juego_Iniciar(&juego, anchoFB, altoFB);

    ultimoCuadro = (float)glfwGetTime();
    while (!glfwWindowShouldClose(ventana)) {
        ahora = (float)glfwGetTime();
        dt = ahora - ultimoCuadro;
        ultimoCuadro = ahora;
        if (dt > 0.05f) dt = 0.05f;

        glfwPollEvents();
        Juego_ProcesarEntrada(&juego, dt);
        Juego_Actualizar(&juego, dt);

        glClearColor(0.01f, 0.015f, 0.045f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        Juego_Dibujar(&juego);

        if (juego.tituloPendiente) actualizarTitulo(ventana);
        glfwSwapBuffers(ventana);
    }

    Juego_Liberar(&juego);
    glfwDestroyWindow(ventana);
    glfwTerminate();
    return 0;
}
