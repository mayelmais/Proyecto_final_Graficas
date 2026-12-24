/*
 * shaders_fuente.c
 * ---------------------------------------------------------------------------
 * Código GLSL de los shaders guardado como texto de C.
 *
 * En C, varios textos seguidos como "abc" "def" se juntan solos en "abcdef".
 * El "\n" al final de cada línea hace que, si hay un error en el shader,
 * el mensaje diga el número de línea correcto.
 * ---------------------------------------------------------------------------
 */
#include "shaders_fuente.h"

/* ============================ SHADER DE ESCENA ============================
 * Dibuja paredes, piso, bolitas y a PacMan (en tercera persona) con
 * iluminación Phong (capítulos "Basic Lighting" y "Light casters").       */

const char *VERTICE_ESCENA =
    "#version 330 core\n"
    "layout (location = 0) in vec3 aPos;\n"      /* posición del vértice   */
    "layout (location = 1) in vec3 aNormal;\n"   /* normal (hacia afuera)  */
    "uniform mat4 modelo;\n"
    "uniform mat4 vista;\n"
    "uniform mat4 proyeccion;\n"
    "out vec3 vPosMundo;\n"   /* posición en el mundo, para la luz         */
    "out vec3 vNormal;\n"
    "out vec3 vLocal;\n"      /* posición sin transformar, para la boca    */
    "void main() {\n"
    "    vec4 mundo = modelo * vec4(aPos, 1.0);\n"
    "    vPosMundo = mundo.xyz;\n"
    /* Como solo usamos escalas iguales en x, y, z, basta con mat3(modelo)
     * para girar la normal junto con el objeto.                           */
    "    vNormal = mat3(transpose(inverse(modelo))) * aNormal;\n"
    "    vLocal = aPos;\n"
    "    gl_Position = proyeccion * vista * mundo;\n"
    "}\n";

const char *FRAGMENTO_ESCENA =
    "#version 330 core\n"
    "in vec3 vPosMundo;\n"
    "in vec3 vNormal;\n"
    "in vec3 vLocal;\n"
    "uniform vec3  uColor;\n"       /* color base del objeto               */
    "uniform vec3  uLuzPos;\n"      /* la luz viaja con PacMan             */
    "uniform vec3  uVistaPos;\n"    /* posición de la cámara               */
    "uniform float uEmision;\n"     /* mayor a 0 = el objeto brilla solo   */
    "uniform float uBoca;\n"        /* mayor a 0 = recortar boca de PacMan */
    "uniform vec3  uColorNiebla;\n"
    "out vec4 FragColor;\n"
    "void main() {\n"
    /* Boca de PacMan: descartamos (no dibujamos) los píxeles que caen
     * dentro de una "cuña" que mira hacia +X en la esfera.                */
    "    if (uBoca > 0.0 && vLocal.x > 0.0) {\n"
    "        float ang = atan(vLocal.y, vLocal.x);\n"
    "        if (abs(ang) < uBoca) discard;\n"
    "    }\n"
    "    vec3 N = normalize(vNormal);\n"
    "    vec3 base = uColor;\n"
    /* Si vemos la cara de atrás de PacMan (su interior, por la boca),
     * la pintamos rojo oscuro y volteamos la normal.                      */
    "    if (uBoca > 0.0 && !gl_FrontFacing) {\n"
    "        N = -N;\n"
    "        base = vec3(0.35, 0.05, 0.05);\n"
    "    }\n"
    "    vec3 L = uLuzPos - vPosMundo;\n"
    "    float d = length(L);\n"
    "    L = L / d;\n"
    "    vec3 V = normalize(uVistaPos - vPosMundo);\n"
    "    vec3 R = reflect(-L, N);\n"
    /* Atenuación: la luz se debilita con la distancia (valores de la
     * tabla del capítulo "Light casters" para un alcance de 50).          */
    "    float aten = 1.0 / (1.0 + 0.09 * d + 0.032 * d * d);\n"
    "    float ambiente  = 0.18;\n"
    "    float difusa    = max(dot(N, L), 0.0);\n"
    "    float especular = pow(max(dot(V, R), 0.0), 32.0) * 0.35;\n"
    "    vec3 color = base * (ambiente + difusa * aten) + vec3(especular * aten)\n"
    "               + base * uEmision;\n"
    /* Niebla: lo lejano se mezcla con el color del fondo y el laberinto
     * se ve más profundo.                                                 */
    "    float dist = length(uVistaPos - vPosMundo);\n"
    "    float niebla = clamp((dist - 3.0) / 12.0, 0.0, 1.0);\n"
    "    FragColor = vec4(mix(color, uColorNiebla, niebla), 1.0);\n"
    "}\n";

/* ============================ SHADER DE BOCA ==============================
 * Se usa en primera persona: dibuja las "mandíbulas" amarillas de PacMan
 * arriba y abajo de la pantalla. Se cierran cuando come una bolita, así se
 * ve la mordida desde adentro. Usa un cuadrado que cubre toda la pantalla
 * (coordenadas de -1 a 1), como el de post-procesamiento de Breakout.     */

const char *VERTICE_BOCA =
    "#version 330 core\n"
    "layout (location = 0) in vec2 aPos;\n"
    "out vec2 vPos;\n"
    "void main() {\n"
    "    vPos = aPos;\n"
    "    gl_Position = vec4(aPos, 0.0, 1.0);\n"
    "}\n";

const char *FRAGMENTO_BOCA =
    "#version 330 core\n"
    "in vec2 vPos;\n"
    "uniform float uCierre;\n"   /* 0 = boca abierta, 1 = cerrada          */
    "out vec4 FragColor;\n"
    "void main() {\n"
    /* El borde de cada mandíbula es una curva (parábola) que baja desde
     * arriba (o sube desde abajo) según uCierre. Con abs(y) una sola
     * fórmula sirve para las dos mandíbulas, porque son simétricas.       */
    "    float borde = mix(1.2, 0.0, uCierre) + 0.25 * vPos.x * vPos.x;\n"
    "    float d = abs(vPos.y) - borde;\n"
    "    if (d < 0.0) discard;\n"
    "    vec3 amarillo = vec3(1.0, 0.85, 0.0);\n"
    /* Más claro en el labio y más oscuro hacia adentro, para dar volumen. */
    "    vec3 color = mix(amarillo * 1.1, amarillo * 0.4, smoothstep(0.0, 0.5, d));\n"
    "    FragColor = vec4(color, 0.93);\n"
    "}\n";
