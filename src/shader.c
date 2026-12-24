/*
 * shader.c
 * ---------------------------------------------------------------------------
 * Compilación de shaders y envío de uniforms (capítulo "Shaders" del libro
 * y clase Shader del juego Breakout).
 * ---------------------------------------------------------------------------
 */
#include <glad/glad.h>
#include <stdio.h>
#include "shader.h"

/* Revisa si falló la compilación de un shader e imprime el error.
 * Sin esto, un error en el código GLSL solo daría una pantalla negra. */
int revisarShader(unsigned int shader, const char *tipo)
{
    int exito;
    char mensaje[1024];
    glGetShaderiv(shader, GL_COMPILE_STATUS, &exito);
    if (exito == 0) {
        glGetShaderInfoLog(shader, 1024, NULL, mensaje);
        printf("ERROR al compilar el shader de %s:\n%s\n", tipo, mensaje);
    }
    return exito;
}

/* Revisa si falló el enlazado (unión) del programa. */
int revisarPrograma(unsigned int programa)
{
    int exito;
    char mensaje[1024];
    glGetProgramiv(programa, GL_LINK_STATUS, &exito);
    if (exito == 0) {
        glGetProgramInfoLog(programa, 1024, NULL, mensaje);
        printf("ERROR al enlazar el programa:\n%s\n", mensaje);
    }
    return exito;
}

unsigned int Shader_Compilar(const char *codigoVertice, const char *codigoFragmento)
{
    unsigned int vs;
    unsigned int fs;
    unsigned int programa;

    /* 1) Crear y compilar el vertex shader (procesa cada vértice). */
    vs = glCreateShader(GL_VERTEX_SHADER);
    glShaderSource(vs, 1, &codigoVertice, NULL);
    glCompileShader(vs);
    revisarShader(vs, "VERTICES");

    /* 2) Crear y compilar el fragment shader (calcula el color de cada píxel). */
    fs = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(fs, 1, &codigoFragmento, NULL);
    glCompileShader(fs);
    revisarShader(fs, "FRAGMENTOS");

    /* 3) Unirlos en un "programa" que la tarjeta de video puede ejecutar. */
    programa = glCreateProgram();
    glAttachShader(programa, vs);
    glAttachShader(programa, fs);
    glLinkProgram(programa);

    /* 4) Ya unidos, los shaders sueltos ya no se necesitan. */
    glDeleteShader(vs);
    glDeleteShader(fs);

    if (revisarPrograma(programa) == 0) {
        return 0;
    }
    return programa;
}

void Shader_Usar(unsigned int programa)
{
    glUseProgram(programa);
}

void Shader_SetMat4(unsigned int programa, const char *nombre, Mat4 *m)
{
    int ubicacion = glGetUniformLocation(programa, nombre);
    /* GL_FALSE = no transponer, porque la matriz ya está por columnas. */
    glUniformMatrix4fv(ubicacion, 1, GL_FALSE, m->m);
}

void Shader_SetVec3(unsigned int programa, const char *nombre, Vec3 v)
{
    int ubicacion = glGetUniformLocation(programa, nombre);
    glUniform3f(ubicacion, v.x, v.y, v.z);
}

void Shader_SetFloat(unsigned int programa, const char *nombre, float v)
{
    int ubicacion = glGetUniformLocation(programa, nombre);
    glUniform1f(ubicacion, v);
}
