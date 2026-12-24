/*
 * shader.h
 * ---------------------------------------------------------------------------
 * Funciones para compilar shaders y mandarles datos. Es lo mismo que hace
 * la clase "Shader" del juego Breakout del libro, pero en C: en lugar de
 * una clase usamos funciones con el prefijo "Shader_" que reciben el número
 * (ID) del programa de shaders.
 * ---------------------------------------------------------------------------
 */
#ifndef SHADER_H
#define SHADER_H

#include "matematicas.h"

/* Compila un vertex shader y un fragment shader, los une en un programa
 * y regresa su número (ID). Regresa 0 si hubo un error. */
unsigned int Shader_Compilar(const char *codigoVertice, const char *codigoFragmento);

/* Activa el programa para los siguientes dibujos. */
void Shader_Usar(unsigned int programa);

/* Mandan datos ("uniforms") desde el programa en C hacia el shader. */
void Shader_SetMat4(unsigned int programa, const char *nombre, Mat4 *m);
void Shader_SetVec3(unsigned int programa, const char *nombre, Vec3 v);
void Shader_SetFloat(unsigned int programa, const char *nombre, float v);

#endif
