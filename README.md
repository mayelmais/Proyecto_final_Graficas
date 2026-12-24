# PacMan 3D - Entrega revisada

Videojuego tipo Pac-Man desarrollado en C99 con OpenGL 3.3, GLFW y GLAD.
Esta versión conserva el movimiento continuo en cuatro direcciones, las tres
perspectivas con transiciones visuales suaves y dos fantasmas que persiguen al
jugador mediante búsqueda BFS.

## Características

- Movimiento continuo en cuatro direcciones, sin diagonales.
- W / Flechas: avanzar o retroceder respecto al rumbo de Pac-Man.
- A / D: girar a izquierda o derecha respecto al rumbo del personaje.
- Los giros perpendiculares se guardan hasta el centro de una casilla.
- Colisiones alineadas con la cuadrícula: el jugador no atraviesa paredes.
- Dos fantasmas con la misma lógica sencilla de persecución BFS.
- Tres cámaras: primera persona, tercera persona trasera y tercera persona frontal-oblicua.
- Transiciones de cámara y rotación visual suavizadas con interpolación angular,
  amortiguación y curva smoothstep. La lógica de movimiento permanece cardinal.
- Puntos pequeños y puntos grandes. Los puntos grandes dan una bonificación
  de 50 puntos; no activan poder ni permiten comer fantasmas.
- Tres vidas y breve invulnerabilidad después de perder una vida.
- Animación de la boca al caminar y al recoger puntos.

## Mecánicas que NO están en esta versión

- No existe túnel ni transporte de un extremo al otro del tablero.
- No existe minimapa 2D.
- No hay modo de poder, fantasmas vulnerables ni posibilidad de comerlos.
- Los fantasmas no implementan cuatro personalidades del arcade original:
  los dos utilizan el mismo algoritmo BFS de persecución de ruta mínima.

## Controles

- W / Flecha arriba: avanzar hacia donde mira Pac-Man.
- S / Flecha abajo: retroceder.
- A / Flecha izquierda: girar a la izquierda.
- D / Flecha derecha: girar a la derecha.
- C: recorrer las tres cámaras.
- 1: primera persona.
- 2: tercera persona trasera.
- 3: tercera persona frontal-oblicua.
- Enter: reiniciar después de ganar o perder.
- Esc: salir.

## Guía de estudio

En `docs/` se incluye la guía exhaustiva en PDF y una copia editable en DOCX. Explica las estructuras, campos, funciones, parámetros, algoritmos, cámaras, mallas, shaders, ciclo principal, compilación y listados completos de código con números de línea.

## Organización del código

- `src/main.c`: inicialización de GLFW/GLAD, callbacks, controles, ciclo principal y título.
- `src/juego.c` / `src/juego.h`: mapa, jugador, bolitas, BFS, fantasmas, colisiones,
  vidas, actualización y renderizado del mundo.
- `src/camara.c` / `src/camara.h`: orientación, seguimiento y transiciones de las tres cámaras.
- `src/malla.c` / `src/malla.h`: cubo, esfera, cuerpo simplificado de fantasma y cuadro de pantalla.
- `src/matematicas.c` / `src/matematicas.h`: operaciones de vectores y matrices 4x4.
- `src/shader.c` / `src/shader.h`: compilación, enlace y envío de uniforms GLSL.
- `src/shaders_fuente.c` / `src/shaders_fuente.h`: código de los vertex y fragment shaders.
- `externo/glad`: cargador de funciones modernas de OpenGL.

## Decisiones técnicas

### Mapa y movimiento

El mapa es una matriz de caracteres de 15 x 15. `#` representa pared, `.` un punto
normal, `o` un punto grande, `P` la posición inicial de Pac-Man, `G` y `H` las
posiciones iniciales de los fantasmas, y el espacio un pasillo. Los bordes están
cerrados. Los centros de las casillas son coordenadas enteras del plano XZ.

El movimiento se resuelve por segmentos entre centros. En cada segmento solo
cambia X o Z. Una dirección perpendicular solicitada se guarda y se aplica cuando
el jugador llega a un centro y la casilla vecina está libre. La dirección opuesta
se permite inmediatamente.

### Fantasmas

Los dos fantasmas usan Breadth-First Search (BFS o búsqueda en anchura). Cada
casilla transitable es un nodo y cada paso cardinal válido es una arista. La
búsqueda calcula la distancia mínima desde la casilla de Pac-Man. En cada centro,
el fantasma elige el vecino con menor distancia y, en empate, evita retroceder
cuando existe otra opción. Ambos comparten el algoritmo; los diferenciamos por
color y velocidad.

### Puntos grandes

Los caracteres `o` crean puntos visualmente más grandes y brillantes. Al recogerlos
se animan hacia la boca y valen 50 puntos (los puntos pequeños valen 10). No hay
temporizador de poder, cambio de color de fantasmas ni colisión que permita
comerlos: tocar un fantasma siempre cuesta una vida.

### Cámaras y suavidad

Las cámaras son primera persona, tercera persona trasera y tercera persona frontal.
La orientación visual (`yaw`) se aproxima al rumbo lógico por el camino angular más
corto. Al cambiar de perspectiva, la posición, el punto de enfoque y el FOV se
interpolan durante 0.72 segundos mediante smoothstep y un arco vertical. Las
transiciones de `camara.c` se conservaron: el suavizado afecta a la representación,
no a la lógica cardinal ni a las colisiones.

## Compilación nativa en Windows con MinGW

Desde CMD, dentro de la carpeta que contiene `src` y `externo`:

```bat
set "PATH=C:\Program Files (x86)\CodeBlocks\MinGW\bin;%PATH%"

gcc -std=c99 -O2 -Iexterno\glad\include -I"C:\GLFW\include" src\*.c externo\glad\src\glad.c -L"C:\GLFW\lib" -lglfw3 -lopengl32 -lgdi32 -o pacman3d_windows.exe

pacman3d_windows.exe
```

El comando utiliza GLFW estático (`libglfw3.a`), OpenGL y GDI32. No requiere
CMake ni Git si GLFW y MinGW ya están instalados en el equipo.

## Alcance / limitaciones conocidas

La persecución BFS calcula rutas mínimas sobre un mapa sin pesos. Los fantasmas
eligen un paso en cada centro; no modelan exactamente la IA original de Blinky,
Pinky, Inky y Clyde. Las cámaras tienen transiciones suaves, pero la cámara no
realiza detección geométrica avanzada para evitar paredes en todos los recorridos.
