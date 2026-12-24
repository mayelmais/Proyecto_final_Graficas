/*
 * matematicas.c
 * ---------------------------------------------------------------------------
 * Código de las funciones de vectores y matrices declaradas en
 * matematicas.h. Se basan en los capítulos "Transformations",
 * "Coordinate Systems" y "Camera" del libro LearnOpenGL.
 * ---------------------------------------------------------------------------
 */
#include <math.h>
#include "matematicas.h"

/* ============================== VECTORES ================================= */

Vec3 v3(float x, float y, float z)
{
    Vec3 r;
    r.x = x;
    r.y = y;
    r.z = z;
    return r;
}

Vec3 v3_suma(Vec3 a, Vec3 b)
{
    return v3(a.x + b.x, a.y + b.y, a.z + b.z);
}

Vec3 v3_resta(Vec3 a, Vec3 b)
{
    return v3(a.x - b.x, a.y - b.y, a.z - b.z);
}

Vec3 v3_escala(Vec3 a, float s)
{
    return v3(a.x * s, a.y * s, a.z * s);
}

/* Producto punto: sirve para medir qué tanto apuntan dos vectores hacia
 * el mismo lado (y para calcular la longitud). */
float v3_punto(Vec3 a, Vec3 b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

/* Producto cruz: da un vector perpendicular a "a" y a "b".
 * Lo usamos para sacar el vector "derecha" de la cámara. */
Vec3 v3_cruz(Vec3 a, Vec3 b)
{
    return v3(a.y * b.z - a.z * b.y,
              a.z * b.x - a.x * b.z,
              a.x * b.y - a.y * b.x);
}

float v3_longitud(Vec3 a)
{
    return sqrtf(v3_punto(a, a));
}

/* Normalizar = dejar el vector con longitud 1 sin cambiar su dirección. */
Vec3 v3_normalizar(Vec3 a)
{
    float l = v3_longitud(a);
    if (l < 0.000001f) {
        return v3(0.0f, 0.0f, 0.0f);   /* evita dividir entre cero */
    }
    return v3_escala(a, 1.0f / l);
}

/* Interpolación lineal: t = 0 da "a", t = 1 da "b", t = 0.5 el punto medio. */
Vec3 v3_mezclar(Vec3 a, Vec3 b, float t)
{
    return v3_suma(a, v3_escala(v3_resta(b, a), t));
}

/* ============================== UTILIDADES =============================== */

float radianes(float grados)
{
    return grados * PI_F / 180.0f;
}

/* Deja "valor" dentro del rango [minimo, maximo]. */
float limitar(float valor, float minimo, float maximo)
{
    if (valor < minimo) {
        return minimo;
    }
    if (valor > maximo) {
        return maximo;
    }
    return valor;
}

/* Regresa el mayor de dos números. */
float mayor(float a, float b)
{
    if (a > b) {
        return a;
    }
    return b;
}

/* ============================== MATRICES ================================= */

Mat4 m4_identidad(void)
{
    Mat4 r;
    int i;
    for (i = 0; i < 16; i++) {
        r.m[i] = 0.0f;
    }
    r.m[0]  = 1.0f;
    r.m[5]  = 1.0f;
    r.m[10] = 1.0f;
    r.m[15] = 1.0f;
    return r;
}

/* Multiplicación de matrices: r = a * b.
 * El orden importa: trasladar * rotar * escalar significa que primero se
 * escala, luego se rota y al final se traslada (se lee de derecha a izquierda). */
Mat4 m4_multiplicar(Mat4 a, Mat4 b)
{
    Mat4 r;
    int c, f, k;
    for (c = 0; c < 4; c++) {            /* columna del resultado */
        for (f = 0; f < 4; f++) {        /* fila del resultado    */
            float suma = 0.0f;
            for (k = 0; k < 4; k++) {
                suma = suma + a.m[k * 4 + f] * b.m[c * 4 + k];
            }
            r.m[c * 4 + f] = suma;
        }
    }
    return r;
}

/* Traslación: mueve el objeto a (t.x, t.y, t.z).
 * Los valores van en la última columna (posiciones 12, 13 y 14). */
Mat4 m4_trasladar(Vec3 t)
{
    Mat4 r = m4_identidad();
    r.m[12] = t.x;
    r.m[13] = t.y;
    r.m[14] = t.z;
    return r;
}

/* Escala: hace el objeto más grande o más chico en cada eje. */
Mat4 m4_escalar(Vec3 s)
{
    Mat4 r = m4_identidad();
    r.m[0]  = s.x;
    r.m[5]  = s.y;
    r.m[10] = s.z;
    return r;
}

/* Rotación alrededor del eje Y (el eje vertical). Ángulo en radianes. */
Mat4 m4_rotarY(float angulo)
{
    Mat4 r = m4_identidad();
    float c = cosf(angulo);
    float s = sinf(angulo);
    r.m[0]  = c;
    r.m[8]  = s;
    r.m[2]  = -s;
    r.m[10] = c;
    return r;
}

/* Proyección en perspectiva (igual que glm::perspective): hace que lo
 * lejano se vea más chico. "fovy" es el ángulo de visión vertical en
 * radianes; "cerca" y "lejos" son los límites de lo que se dibuja. */
Mat4 m4_perspectiva(float fovy, float aspecto, float cerca, float lejos)
{
    Mat4 r;
    int i;
    float f = 1.0f / tanf(fovy * 0.5f);
    for (i = 0; i < 16; i++) {
        r.m[i] = 0.0f;
    }
    r.m[0]  = f / aspecto;
    r.m[5]  = f;
    r.m[10] = (lejos + cerca) / (cerca - lejos);
    r.m[11] = -1.0f;
    r.m[14] = (2.0f * lejos * cerca) / (cerca - lejos);
    return r;
}

/* Matriz de vista "LookAt" (igual que glm::lookAt, capítulo "Camera").
 * Pone la cámara en "ojo" mirando hacia "objetivo". Primero arma tres
 * vectores perpendiculares (derecha, arriba y frente) y luego mueve todo
 * el mundo al revés de donde está la cámara. */
Mat4 m4_mirarA(Vec3 ojo, Vec3 objetivo, Vec3 arriba)
{
    Vec3 f = v3_normalizar(v3_resta(objetivo, ojo));   /* hacia dónde ve */
    Vec3 s = v3_normalizar(v3_cruz(f, arriba));         /* derecha        */
    Vec3 u = v3_cruz(s, f);                             /* arriba real    */

    Mat4 r = m4_identidad();
    r.m[0] = s.x;   r.m[4] = s.y;   r.m[8]  = s.z;
    r.m[1] = u.x;   r.m[5] = u.y;   r.m[9]  = u.z;
    r.m[2] = -f.x;  r.m[6] = -f.y;  r.m[10] = -f.z;
    r.m[12] = -v3_punto(s, ojo);
    r.m[13] = -v3_punto(u, ojo);
    r.m[14] =  v3_punto(f, ojo);
    return r;
}
