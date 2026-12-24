/*
 * matematicas.h
 * ---------------------------------------------------------------------------
 * Mini biblioteca de matemáticas 3D: vectores de 3 componentes y matrices
 * de 4x4. Aquí solo van las declaraciones (prototipos); el código de cada
 * función está en matematicas.c.
 *
 * Las matrices se guardan "por columnas" (column-major), que es el orden
 * que espera OpenGL: el elemento (fila f, columna c) está en m[c * 4 + f].
 * ---------------------------------------------------------------------------
 */
#ifndef MATEMATICAS_H
#define MATEMATICAS_H

#define PI_F 3.14159265f

/* Un vector (o un punto) en 3D. */
typedef struct {
    float x;
    float y;
    float z;
} Vec3;

/* Una matriz de 4x4 guardada en un arreglo de 16 números. */
typedef struct {
    float m[16];
} Mat4;

/* ------------------------------ Vectores --------------------------------- */
Vec3  v3(float x, float y, float z);           /* crear un vector          */
Vec3  v3_suma(Vec3 a, Vec3 b);                 /* a + b                    */
Vec3  v3_resta(Vec3 a, Vec3 b);                /* a - b                    */
Vec3  v3_escala(Vec3 a, float s);              /* a * s                    */
float v3_punto(Vec3 a, Vec3 b);                /* producto punto           */
Vec3  v3_cruz(Vec3 a, Vec3 b);                 /* producto cruz            */
float v3_longitud(Vec3 a);                     /* tamaño del vector        */
Vec3  v3_normalizar(Vec3 a);                   /* dejarlo de tamaño 1      */
Vec3  v3_mezclar(Vec3 a, Vec3 b, float t);     /* punto intermedio a..b    */

/* ------------------------------ Utilidades ------------------------------- */
float radianes(float grados);
float limitar(float valor, float minimo, float maximo);
float mayor(float a, float b);

/* ------------------------------ Matrices --------------------------------- */
Mat4 m4_identidad(void);
Mat4 m4_multiplicar(Mat4 a, Mat4 b);
Mat4 m4_trasladar(Vec3 t);
Mat4 m4_escalar(Vec3 s);
Mat4 m4_rotarY(float angulo);
Mat4 m4_perspectiva(float fovy, float aspecto, float cerca, float lejos);
Mat4 m4_mirarA(Vec3 ojo, Vec3 objetivo, Vec3 arriba);

#endif
