# MGR para Minix/QL: plan y estado

Estado (2026-12-27): **funciona en sQLux**. Fases 0-8 hechas; de la 9 están los ratones, el
cursor rápido y la copia desplazada, y falta el color. No se ha probado en un QL real. El uso
está en el README y en `man mgr`; el detalle de cada fase, en el §15.

Los apartados 1 a 12 son el **plan original** (2026-12-22) y se conservan como referencia:
hablan en futuro y algunas cosas se hicieron de otra manera (manda lo que dicen el §13 y el §15).

Fuente analizada: `mgr/` (MGR 0.69, Linux/Sun, Broman/Haardt/Uhler, ~320 KB de C
en el servidor, 123 fuentes, iconos, menús, clientes de ejemplo). Documentación:
`mgr/MGR-HOWTO.txt`, `mgr/src/Versions/README.Coh` (port a Coherent, el más
parecido a lo que haremos: sistema pequeño sin X, con driver propio de bitmap).

## 1. Resumen y viabilidad

MGR es un servidor gráfico monolítico (ventanas + emulador de terminal gráfico +
gestor de ventanas + menús, todo en un único proceso) que habla con los
clientes **a través de pseudo-terminales** y con el hardware a través de una
librería pequeña (`libbitblit`). Esa arquitectura es la razón de que sea
portable a un sistema tan modesto como Minix 1.5 en un 68000 sin MMU: no hay
sockets, ni memoria compartida, ni threads, ni librerías de widgets.

Es viable. Las tres piezas difíciles son, por este orden:

1. **Los ptys y `select()`**, que Minix 1.5 no tiene (el servidor se basa en
   ellos de arriba abajo).
2. **El driver de pantalla** (`libbitblit` para el formato de pantalla del QL) y
   que sea lo bastante rápido en un 68008/68000 a 7,5 MHz.
3. **La memoria**: servidor + fuentes + bitmaps de ventana en un sistema de
   768 KB–1 MB, con `int` de 16 bits (`-mshort`) y sin MMU (fork por
   "shadowing").

El ratón QIMI y la desactivación de la consola, que son lo que pediste
resaltar, son comparativamente sencillos (secciones 5 y 6): el hardware es simple
y el framebuffer está en memoria accesible directamente desde modo usuario.

## 2. Cómo está construido MGR (lo que importa para el port)

```
mgr/src/src/
  mgr/         servidor (~60 ficheros .c, ~320 KB): mgr.c bucle principal,
               put_window.c (emulador de terminal+gráficos, 1435 líneas),
               new_window.c, do_menu.c, do_button.c, cut.c, font_subs.c, ...
  libbitblit/  una carpeta por plataforma: bit_blit, bit_line, bit_point,
               bit_on, bit_size, bit_destroy, bit_initscreen...
               (sunmono 624 líneas, linux 1972, coherent, colorport, blit =
               versión C genérica con plantillas m4, 3b1...)
  libmgr/      librería para los clientes (m_*.c, get_*/set_* por secuencias ESC)
  clients/     ejemplos (bounce, grav, grid...), misc (show, rotate), bitblit/simple...
  tools/       bitmaptoc, fonttoc
mgr/usr/       font/ (123 fuentes, ~1 MB), icon/, menus/, misc/ (termcap), include/mgr/
```

Flujo en tiempo de ejecución (`mgr/mgr.c`):

- `bit_initscreen()` devuelve el framebuffer; `ms_init()` abre el ratón.
- Bucle principal: **`select()`** sobre {ratón, teclado (fd 0), fd maestro de
  cada ventana}. Teclado → `write()` al pty de la ventana activa. Salida de pty →
  `put_window()` dibuja en el bitmap.
- Cada ventana: `getapty()` abre `/dev/ptypX`, `fork()`, el hijo hace `setsid`,
  abre `/dev/ttypX` como fd 0/1/2 y `exec` de la shell (`mgr/getshell.c`).
- Los clientes (libmgr) hablan al servidor con secuencias ESC escritas en su
  tty y reciben eventos como texto por el mismo tty. Con `TERM=mgr` hasta
  `vi`/`sh` funcionan sin ser clientes MGR.

Configuración por `Configfile.m4` + `Configure` + makefiles con `include`
(necesitan m4 GNU y make GNU). **No** las usaremos: compilamos en cruzado con
gcc `-mshort` desde `ql/` como el resto de comandos (ver §10).

## 3. Entorno destino: restricciones que condicionan el diseño

Sacadas de `README.md`, `ql/doc/DEVEL.md`, de las notas del proyecto y de
`src/kernel`:

| Hecho | Consecuencia para MGR |
|---|---|
| 68000/68008, sin MMU, `int` = 16 bits (`gcc -mshort`), objetos ≤ 32767 bytes | Revisar todo `int` que guarde tamaños/offsets de bitmap; los bitmaps grandes se reparten o se acceden por puntero a memoria "fija" (la pantalla no es un objeto C). Ver las trampas `-mshort` ya documentadas (`-Os`, `p[-1]`, K&R+long, `%ld`). |
| Minix corre como **un único job QDOS**; el kernel recibe el tick de 50 Hz por `MT.LPOLL` y los syscalls entran por `TRAP #5` | No hay vectores propios: las interrupciones adicionales (ratón) hay que colgarlas de las listas de QDOS (`MT.LXINT`). |
| Los procesos usuario corren en **modo usuario sin MMU**; el framebuffer está en `0x20000` | MGR puede escribir directamente en la pantalla; basta que el kernel le diga dónde está (ioctl) y le "ceda" la consola. No hace falta `mmap`. |
| Pantalla QL modo 4: 512×256, 128 bytes/línea, **2 planos entrelazados por bytes** (byte par = verde, byte impar = rojo, 8 píxeles por palabra), 4 colores | No es un framebuffer mono ni "chunky". Ver §4. |
| Consola de texto en `src/kernel/qlvdu.c` (8x8 → 64 col, 6x8 → 85 col), teclado vía QDOS `IO.FBYTE` en `qlio.c` → `kbdput(c, CONSOLE)` | El teclado ya llega como caracteres a `/dev/console` en modo raw: MGR (fd 0) lo puede leer tal cual. Solo hay que apagar la **salida** de la consola. |
| Drivers de caracteres nuevos viven en el slot `FLOPPY` (`qlio.c`, majors 7–10: fm, qlctl, rtc, qdos) | `/dev/mouse` y `/dev/vdu` van igual (majors 11, 12), sin añadir tareas. |
| `tty.c` ya tiene `O_NONBLOCK` (EAGAIN) en lectura | Base para el `select()` simulado (§7). |
| **No hay**: ptys, `select`, `gettimeofday`, `usleep`, `strcasecmp`, `setreuid`, `fchmod`, `getdtablesize`, sockets, shm. | Capa de compatibilidad `ql/mgr/compat/` (libc) + ptys en kernel. |
| `NR_PROCS` 32, `OPEN_MAX` 20 por proceso, `NR_FILPS` 64, `_NSIG` 16 (SIGCHLD=17 queda fuera de `_NSIG`) | MGR define `MAXWIN 24`: bajar a ~8–10 ventanas. No contar con SIGCHLD (comprobar si MM lo entrega); detectar fin de ventana por EOF/EIO del pty. |
| `fork()` = "shadowing": el hijo conserva las direcciones del padre y las imágenes se intercambian en RAM | `fork` del servidor grande es caro en RAM y tiempo. Mitigación en §8. |
| RAM típica 768 KB–1 MB (c68 ya exige RAMTOP 1024), kernel+FS+MM+ramdisk ocupan una parte | Presupuesto de memoria explícito (§9) y medir pronto. |
| Reglas del proyecto: `src/` se mantiene como el original salvo arreglos; preguntar antes de cambios no-fix; preferir adaptar `ql/` | Los añadidos de kernel (ptys, vdu, mouse) son **código nuevo** al estilo de `qlio.c` pero tocan `src/kernel`, `src/fs/table.c`: **pedir confirmación antes** (ver preguntas §13). `mgr/` se deja intacto y se parchea desde `ql/mgr/`. |

## 4. Pantalla: `libbitblit/ql`

### 4.1 Interfaz a implementar

La API de `libbitblit` es pequeña (`mgr/usr/include/mgr/bitblit.h`):
`bit_initscreen`, `bit_blit`, `bit_line`, `bit_point`, `bit_on`, `bit_size`,
`bit_destroy`, `bit_alloc/bit_create` (comunes, en `libbitblit/bitmap`),
`bit_bytescroll`, `bit_grafscreen/bit_textscreen`, y la paleta
(`setpalette/getpalette`, no-op en monocromo). Hay 16 funciones raster (ROPs)
`DST = f(SRC, DST)`.

Punto de partida recomendado: **`libbitblit/sunmono`** (C portable, monocromo, 624
líneas, con `rops`/`test_rop` para pruebas aleatorias) y **`blit`** (genérico,
más lento por m4) como referencia de resultados.

### 4.2 Decisión de formato (la importante)

La pantalla QL entrelaza dos planos de 1 bit por byte. Opciones:

| Opción | Descripción | Pros | Contras |
|---|---|---|---|
| **A (recomendada, fase 1)** | Los bitmaps en memoria son 1 bpp empaquetados (formato MGR estándar, fuentes e iconos sin conversión). La pantalla se escribe con **máscara de planos**: ROP aplicado a ambos planos (blanco = G+R) o solo al verde (pantalla "fósforo verde", la mitad de accesos). Mem→pantalla expande cada byte con tabla de 256 palabras; pantalla→mem lee un plano. | Reutiliza `sunmono` casi entera; fuentes/iconos/`save-under` ocupan 1/2 que en formato pantalla; cualquier cliente MGR funciona. | Copia pantalla↔memoria con conversión (más lenta que una copia pura). |
| B (fase 2, color) | Bitmaps de profundidad 2 con el mismo formato que la pantalla (`depth=2`), como `colorport` en MGR. | 4 colores reales (negro, rojo, verde, blanco), blit pantalla↔memoria sin conversión. | Duplica memoria y trabajo; los clientes mono deben pasar por conversión. |
| C | Copia en RAM de pantalla completa (16 KB 1bpp) y volcado al framebuffer por rectángulos "sucios". | Muy sencillo de depurar. | 16 KB extra y latencia; descartada salvo para depurar en host. |

Plan: A con máscara de planos configurable (`MGRPLANES=g|r|gr`), dejar B para
cuando todo lo demás funcione.

### 4.3 Rendimiento

- Fase 1: C (gcc `-O1`, no `-Os`) para validar. La operación crítica es el
  **scroll de ventana** (`bit_bytescroll` / blit pantalla→pantalla), el
  relleno de texto de `put_window` y el movimiento del cursor del ratón.
- Fase 2: ensamblador 68000 para los bucles internos (`do_blit` estilo
  `coherent/do_blit.s`, alineado a byte, una versión por ROP crítico: SRC, XOR,
  OR/AND-NOT para el cursor). Recordar que el desplazamiento de bits debe hacerse
  **por plano** (el byte del plano verde y el rojo están alternados), no con
  `lsl.l` sobre palabras.
- El cursor del ratón en MGR se dibuja por software (`MOUSE_OFF/ON`: guarda lo
  de debajo y dibuja) → 16×32 de `bit_blit` por movimiento. Con QIMI (cientos de
  pasos/s) hay que **agrupar** movimientos y dibujar solo el último por vuelta
  del bucle.
- Pruebas: llevar `sunmono/test_randops.c` y `test_rop.c` al **host** (con un
  framebuffer simulado de 32 KB en formato QL) y comparar contra la versión
  genérica antes de probar en sQLux. Es la parte más fácil de hacer con TDD.

### 4.4 Tamaño de pantalla y fuentes

512×256 con fuente 8×8 = 64×32 caracteres (no caben 80 columnas con 8 de ancho).
Fuentes MGR disponibles de ≤8 px: `*-8x8` (apeaus, cp850, is8859-*, vga-rom),
`courier-7x10`, `octal-7x14`, `rimrock-8x10`. Hay que **crear una 6x8** (a
partir de `src/kernel/qlfnt6.c`, con `tools/fonttoc` en sentido inverso o un
script Python) para tener 85 columnas, y dejar fuentes 8x8/8x10/8x14 para
ventanas con menos columnas. Seleccionar un subconjunto pequeño (5–10 fuentes,
< 40 KB) para la imagen; el resto queda como paquete opcional.

## 5. Ratón QIMI

### 5.1 Hardware (confirmado con la emulación de `~/src/sQLux/qimi.c`, basada en
las notas de Dave Westbury)

| Dirección | Lectura/escritura | Contenido |
|---|---|---|
| `$1BF9C` | R | botones, bit 4 = derecho, bit 5 = izquierdo, **0 = pulsado** |
| `$1BFBC` | R | movimiento: bit 2 = paso X, bit 4 = dirección X (1 = derecha), bit 5 = paso Y, bit 0 = dirección Y (1 = arriba). La lectura **no** tiene efectos. |
| `$1BFBE` | R/W | **acuse**: cualquier acceso borra los flags de paso y habilita la interrupción |

La QIMI sustituye el conector del ZX8302 y señala cada paso con la **interrupción
externa del ZX8302** (bit 4 de `$18021`, nivel IPL 2). En el circuito real, si
llega movimiento mientras hay un paso pendiente no se cuenta: el servicio tiene
que ser **rápido** para no perder pasos.

### 5.2 Driver de kernel (`src/kernel/qlmouse.c`, estilo `qlio.c`)

1. Alta de un servidor de interrupción externa con `MT.LXINT` (trap #1; el
   número de función y los registros scratch exactos hay que comprobarlos en la
   documentación de QDOS/Minerva — el bloque de enlace es `{next, rutina}` como
   el de `MT.LPOLL` de `qlmpx.s`; el bloque debe permanecer en memoria).
2. La rutina (modo supervisor, pila de QDOS, igual que `pollrt`): leer
   `$1BFBC`, decodificar `dx/dy` (±1 por eje), leer `$1BF9C`, tocar `$1BFBE`
   (acuse) y meter un paquete en un **buffer circular** (64–128 entradas, sin
   llamadas a nada). No toca estructuras de Minix ni despierta tareas desde ahí.
3. En el siguiente tick de 50 Hz (`kb_timer` → `interrupt(FLOPPY)` ya existe) la
   tarea vuelca el buffer a la cola de `/dev/mouse` y despierta al lector
   (`REVIVE`). Latencia ≤ 20 ms: suficiente para un cursor.
4. Fallback de pruebas: si no se logra la interrupción (o no hay QIMI), sondear
   `$1BFBC` desde `pollrt` a 50 Hz → pierde pasos pero permite ver algo.
5. **Protocolo de `/dev/mouse`**: paquetes de 3 bytes estilo MouseSystems
   (botones + dx + dy con signo) acumulados entre lecturas. Así `mouse.c` de MGR
   solo necesita un tipo nuevo `qimi` además de los seriales ya existentes.
   ioctl de configuración: resolución/aceleración, y `FIONREAD` para el
   `select()` simulado.
6. Riesgo: un SMSQ/E con Pointer Environment (`PTR_GEN`) ya atiende la QIMI por
   su cuenta. Debe documentarse "usar sin Pointer Environment" o detectar la
   presencia (leer sysvars del PE) y avisar.
7. Pruebas: sQLux ya emula QIMI (`qimi.c`) y su servidor MCP tiene `mouse_move`
   y `mouse_buttons` → test automático "mover N pasos, leer `/dev/mouse` y
   comparar". En real: probar en Minerva con QIMI y, si se puede, en Gold
   Card/SGC (la caché 68020 no debe ver `$1BFxx`: zona de E/S).

### 5.3 Otros ratones (después)

- **Serie** (Microsoft / MouseSystems / MMSeries / Logitech) ya está soportado
  por `mgr/mouse.c`: en Minix/QL los puertos ser1/ser2 son líneas `tty`
  (`/dev/tty1`, `/dev/tty2`, `rs232.c`), así que basta `MGRMOUSE=/dev/tty1`
  y el tipo. Sólo comprobar niveles (RS232 vs. ZX8302) y velocidad (1200 baud).
- Ratón por **teclado** (flechas + teclas como botones): útil para desarrollo sin
  QIMI y para sistemas sin ratón. MGR ya tiene "Buckey keys" (`do_buckey.c`).
- Otros interfaces (Q68/Q40 nativos, ratón tipo Atari por IPC, etc.): cada uno
  es un `qlmouse_xxx.c` que alimenta el mismo `/dev/mouse` con el mismo formato.

## 6. Consola: cederla a MGR y recuperarla

Hoy `qlvdu.c` (`out_char`) escribe directamente en `0x20000` para todo lo que
se imprime en la consola (incluidos `printf` del kernel y mensajes de procesos
que escriben en `/dev/console`). Si MGR dibuja a la vez se estropean mutuamente.

Diseño propuesto, mínimo y sin tocar el tty:

1. **`/dev/vdu`** (char, major 12, en `qlio.c`) con ioctls:
   - `VDU_INFO`: devuelve `{base, stride, width, height, planes, mode}` (hoy
     `0x20000`, 128, 512, 256, 2, modo 4).
   - `VDU_GRAPHICS` (on): activa un flag global `vdu_gfx` y guarda el estado de
     la consola (cursor, atributos, pantalla — opcionalmente salvar los 16/32 KB en
     memoria; ver nota).
   - `VDU_TEXT` (off): restaura la consola y repinta.
   El flag se libera **automáticamente al cerrarse** el descriptor (hook ya
   existente `ql_close`, igual que `/dev/qdos`) para que un MGR que muere no deje
   la pantalla muerta.
2. En `out_char()` y `vducursor()`: `if (vdu_gfx) return;` (descartar, o guardar
   los últimos N bytes en un anillo pequeño y volcarlos a `/dev/console` al
   volver, para no perder mensajes de error del kernel).
3. `panic()`/`printf` de emergencia del kernel: forzar `vdu_gfx = 0` y borrar para
   que siempre se vea el motivo.
4. **Teclado**: no cambia. MGR abre `/dev/console` en raw (`set_tty`) y lee los
   caracteres; ya llegan con `kbdput`. Teclas especiales de `kbd_key` (cursores
   → `ESC [ A..D`, alt → bit 7) sirven para los *Buckey keys* de MGR (se podría
   mapear ALT a "Buckey").
5. Modo de pantalla: QDOS puede estar en modo 8 (256×256×8 colores, formato
   distinto). `vduinit` ya asume modo 4; el flujo de `qlboot` debe asegurarlo
   (`MT.DMODE` o escribir el registro `$18063`/sysvar) antes de `VDU_GRAPHICS`.
6. Nota de memoria: salvar la pantalla de texto = 32 KB → no hace falta si al
   volver se repinta desde el mapa de caracteres. Si la consola no mantiene un
   mapa de caracteres (`qlvdu.c` solo guarda atributos de cursor), basta con
   borrar la pantalla al salir y avisar con un `redraw`.
7. Alternativa para ver "dos mundos": un tty adicional (`tty1`) sólo de salida
   a ventana en MGR (la consola de MGR sería un pty). Para empezar basta lo de
   arriba.

## 7. ptys y `select()` (el trabajo real de kernel)

MGR necesita N pares maestro/esclavo y esperar entrada en varios descriptores.
Minix 1.5 tiene un solo `tty_task` con tabla de líneas (`tty_struct[NR_CONS +
NR_RS_LINES]`), `O_NONBLOCK` en lectura de tty y `SUSPEND`/`REVIVE`.

### 7.1 ptys (recomendado: en `tty.c`)

- Añadir `NR_PTYS` (8–10) líneas al final de `tty_struct`; cada pty = una línea
  *esclava* (`/dev/ttypN`, major 4, minors nuevos) más un dispositivo *maestro*
  (`/dev/ptypN`, major nuevo 11 o minors altos de major 4).
- Lado esclavo = disciplina de línea normal (cooked/raw, echo, ioctl); su
  "hardware" no es un UART sino la cola maestra:
  - lo que el esclavo escribe (`out_char`) va a una cola `master_in` (lo lee
    MGR);
  - lo que el maestro escribe entra por la ruta de `in_char` del esclavo (como
    `kbdput`).
- Semántica a respetar: lectura bloqueante y `O_NONBLOCK` en el maestro; EOF/EIO
  al cerrar el último esclavo; ioctl de modos (`TIOCGETP/SETP/GETC/SETC`) en el
  esclavo (para `sh`, `vi`...); tamaño de ventana (`TIOCSWINSZ`) no existe en 1.5
  → MGR lo comunica por su propio protocolo ESC.
- Mismo patrón que `rs232.c`; es unas 300–500 líneas de C.
- **Pedir confirmación**: toca `src/kernel/tty.c`, `tty.h` y `src/fs/table.c`.
  Alternativa que no toca `tty.c`: pty como driver propio en `ql/` y `qlio.c`
  (más código duplicado: tiene que reimplementar la disciplina de línea).

### 7.2 `select()`

Tres alternativas, en orden de esfuerzo creciente:

1. **Shim en libc (empezar por aquí)**: `select()` implementado en
   `ql/mgr/compat/select.c` sondeando: `ioctl(fd, FIONREAD)` (nuevo en tty/pty/
   `/dev/mouse`, solo lectura de contador) y `pause()`/`alarm` de 1 tick entre
   rondas; el timeout con `time()`/ticks. Latencia ≤ 20 ms, consumo de CPU bajo.
   No toca MM/FS.
2. **Syscall `select`/`poll` en MM/FS**: correcto y eficiente, pero toca los
   fuentes originales de FS (preguntar).
3. **Reescritura del bucle de `mgr.c`** (600 líneas) para multiplexar con un solo
   descriptor: un dispositivo `/dev/mgr` donde el kernel entregue paquetes
   `{tipo, ventana, datos}` de ptys, ratón y teclado. Es el diseño más limpio
   para sistemas sin `select`, pero obliga a mantener un fork de `mgr.c`.

Recomendación: 7.1 + 7.2(1). Si el polling resultase lento, pasar a 7.2(2).

### 7.3 Otras carencias de libc

Capa `ql/mgr/compat/` con: `select`, `gettimeofday` (a partir de `time()` +
ticks), `usleep`, `strcasecmp`, `getdtablesize`, `setreuid/setregid/fchmod/
fchown` (stubs), `utmp` (stub), `sys/time.h`, `sys/ioctl.h`, `termios` ya existe.
El servidor usa `<sys/time.h>` en 12 puntos y `<sys/ioctl.h>` en 5.

## 8. Procesos: `fork` y arranque de ventanas

Un `fork()` del servidor completo (cientos de KB) por cada ventana nueva cuesta
RAM y tiempo, pues el hijo mantiene las direcciones del padre y se intercambian
imágenes. Diseño:

- El servidor, **antes** de reservar memoria, hace `fork` de un **lanzador
  pequeño** (`mgrspawn`, pocos KB, `exec`'d como programa aparte) que queda
  esperando órdenes por una tubería (`{pty esclavo, comando, argv}`) y
  hace él el `fork/setsid/open/exec` de cada ventana.
- Fin de ventana: EOF/EIO en el pty maestro + `wait()` en el lanzador.
- Si el `fork` directo fuese aceptable (medir), se descarta este paso.
- `setsid` y control de terminal: comprobar qué hace Minix 1.5 (hay prototipo
  en `unistd.h`; probablemente no sea real). `getshell.c` ya tiene `#ifdef
  NO_SETSID`.

## 9. Memoria: presupuesto (estimaciones a medir en la fase 5)

| Concepto | Estimación |
|---|---|
| Servidor (`mgr`) texto+datos, `-mshort -O1`, sin MOVIE/SHARE/mgrlogin | 80–120 KB |
| Buffers por ventana (`shellbuf`, estado, `MAXBUF` 80) | 2–6 KB × N |
| Bitmaps de ventana / "save-under" 1 bpp (p. ej. 400×200 ≈ 10 KB) | 5–12 KB × N ventanas ocultas |
| Fuentes cargadas (8x8 ≈ 2 KB, 8x14 ≈ 3.6 KB, `courier-7x10`...) | 5–30 KB |
| Iconos / menús / cursores | 5–10 KB |
| Pila/heap, libc, `mgrspawn` | 10–20 KB |
| Total servidor con 4–6 ventanas | **~200 KB** |

Escalones objetivo: 640 KB (muy justo: pocas ventanas, sin cut&paste), 896 KB, 2048 KB y 4096 KB (ver §13).
Reducir con: sin cut&paste, sin menús extendidos, pocas ventanas, fuentes bajo
demanda. MGR ya tiene opciones de compilación para ello (`Configfile.m4`:
`smallbanner`, `thinborder`, `extendedmenus`, `hotkeys`, `cutpaste`, `movie`).

## 10. Estructura del trabajo en el repositorio

`mgr/` se queda **intacto** (como `src/`); todo lo nuestro va a `ql/`:

```
ql/mgr/
  build_mgr.sh        cross-build (gcc -mshort -O1, como build_usr.sh)
  config.h            defines que sustituyen a Configfile.m4 (QL, MONO, sin MOVIE...)
  libbitblit_ql/      bit_blit.c, bit_line.c, ..., blit68k.s, tests de host
  compat/             select.c gettimeofday.c usleep.c ... (libc que falta)
  patches/            parches mínimos sobre mgr/ (si hacen falta), aplicados al compilar
  mgrspawn.c          lanzador
  rc/                 /etc/mgr/rc.mgr, startup, menus
  doc/MGR.md          manual de uso y de instalación
src/kernel/qlmouse.c, qlvdu.c(+vdu_gfx), qlio.c(+/dev/vdu,/dev/mouse), tty.c(+ptys)
```

Imagen: `/usr/mgr` en la partición `usr` (ver `ql/mkusr.sh`, `ql/mkwin`):
`/usr/mgr/bin`, `font`, `icon`, `menus`, `lib`. Ejecutables: `mgr`, `mgrspawn`,
`startmgr`, clientes (`bounce`, `show`, `set_console`...), libmgr como `libmgr.a`.

## 11. Fases, entregables y pruebas

Cada fase termina con algo que se puede probar en sQLux (usar `SPEED=0` en los
`.ini` de test que no dependan del tiempo; las herramientas `ql/tools/runcmds.py`
y `qtest.py`, y el MCP `sqlux` con `capture_screen`, `mouse_move`,
`mouse_buttons`, `read_memory`).

| Fase | Contenido | Prueba / criterio de "hecho" |
|---|---|---|
| **0** Preparación | Decidir las preguntas de §13. Comprobar que `gcc -mshort` compila los fuentes (solo compilación, `-fsyntax-only`) y listar errores por categorías (tipos, includes, funciones que faltan). Hacer inventario de funciones libc usadas por `mgr/`, `libmgr` y los clientes elegidos (`nm`/`grep`). | Lista de carencias cerrada; `ql/mgr/` creado. |
| **1** Pantalla y consola | `/dev/vdu` (`VDU_INFO`, `VDU_GRAPHICS`, `VDU_TEXT`, auto-restore al cerrar), `vdu_gfx` en `qlvdu.c`. Programa de prueba que dibuja un patrón. | En sQLux: al entrar en gráficos la consola no pisa, al salir (o al morir el proceso) vuelve el texto. |
| **2** `libbitblit/ql` | Port de `sunmono` con máscara de planos; versión C. Pruebas aleatorias de ROPs en host (formato QL simulado) y luego en sQLux; benchmark de `bit_blit` y scroll. | `test_rop`/`rops` OK; captura de pantalla de referencia; ~tiempos de medio y de scroll. |
| **3** Ratón QIMI | `qlmouse.c`, `/dev/mouse`, `MT.LXINT`, buffer circular, `FIONREAD`; programa `mousetest` que dibuja el cursor y los botones. Fallback por sondeo y ratón por teclado. | sQLux (MCP `mouse_move`/`mouse_buttons`) y luego QL real con QIMI: sin pérdida de pasos con movimientos rápidos. |
| **4** ptys + `select` | ptys en `tty.c` (o en `ql/`), `FIONREAD`, shim `select()`. Prueba: programa que abre un pty, lanza `sh` y repite la salida; `vi` en el esclavo. | `echo`, `ls`, `vi`, Ctrl-C en el esclavo, EOF al salir. |
| **5** Servidor mínimo | Compilar `mgr/` con `config.h` propio, sin MOVIE/SHARE/login; stubs; arrancar con una fuente 8x8, un cursor, una ventana con `sh`. | Primera captura de pantalla con una ventana y un prompt. Medir memoria real. |
| **6** Funcionalidad | Varias ventanas, menús, mover/redimensionar, iconos, `libmgr` y clientes de ejemplo (`bounce`, `grav`, `show`), `mgrspawn`, `TERM=mgr` en `termcap`, secuencias `rc.mgr`. | Demo con 3 ventanas (`sh`, `vi`, `bounce`) con ratón. |
| **7** Rendimiento y recortes | Ensamblador para los bucles de blit y scroll, fuente 6x8, reducción de memoria, límites de ventanas, ajuste de acelerador del ratón. | Medidas antes/después; 85 columnas; RAMTOP objetivo. |
| **8** Integración | `ql/build_mgr.sh` en `build_usr.sh`, `/usr/mgr` en la imagen win y en el disco de 720 KB (versión recortada o sin fuentes), documentación (`ql/doc/MGR.md`, README, man), commit. | Imagen limpia arranca y `startmgr` funciona. |
| **9** Extras | 4 colores (opción B de §4.2), otros ratones, SGC/Q68 con más resolución, modo 85 columnas por defecto, cortar/pegar, clientes adicionales (`mgrmail`, etc.). | A pedir. |

Orden de riesgo: las fases 1–4 son independientes entre sí (se pueden hacer en
paralelo y probar sin MGR); la 5 las junta.

## 12. Riesgos y cómo se mitigan

| Riesgo | Mitigación |
|---|---|
| `int` de 16 bits rompe cálculos de tamaño/offsets en MGR (bitmaps, `bit_size`, buffers > 32 KB) | Revisión sistemática en fase 0 con un `-Wconversion`/`-Wall`; tipos `long` donde haga falta; bitmaps de pantalla vía puntero (no objetos C). |
| Miscompilaciones de gcc `-mshort` (`-Os`, `p[-1]`, K&R con long) ya vistas en el proyecto | Compilar `-O1`; tests unitarios de blit en host y en Minix; prototipos ANSI (MGR ya los usa). |
| Rendimiento del 68008 con 2 planos entrelazados | Fase 1 con solo plano verde (la mitad de accesos); ASM en fase 7; actualizaciones agrupadas del cursor. |
| Falta de RAM al hacer `fork` del servidor | `mgrspawn`, ventanas ≤ 8, fuentes bajo demanda, medir pronto. |
| Interrupción externa QDOS: forma exacta de `MT.LXINT`, registros, nivel y compatibilidad con Pointer Environment | Prototipo aislado en `ql/phase2` (como `poll.c`); sQLux como base y comprobación en real; fallback por sondeo. |
| Los ptys en `tty.c` rompen el tty actual (consola/serie) | Pruebas de regresión con `runcmds.py` (login, `vi`, `stty`) antes y después; flag de compilación `NR_PTYS=0`. |
| Dependencias de licencia: MGR es © Bellcore (no se puede vender), COPYRIGHT en el repo | Mantener `mgr/COPYRIGHT` y las cabeceras; no mezclar con la parte propia que no se pueda; avisar en el README. |
| Código de MGR para Linux asume POSIX (`select`, `sigaction`...) | Capa compat + parches mínimos aislados en `ql/mgr/patches/`. |

## 13. Decisiones tomadas (2026-12-22)

- Se pueden modificar **tanto `src/` como `mgr/`**; **nada de parches**: se edita
  directamente (se ignora `ql/mgr/patches/` y todo lo dicho sobre parches más
  arriba). Código nuevo propio de QL en `ql/mgr/` o en `src/kernel` según toque.
- Escalones de RAM objetivo: **640 KB, 896 KB, 2048 KB y 4096 KB**. A 640 KB
  habrá que recortar (pocas ventanas/fuentes, sin cut&paste); cada escalón superior
  puede activar más opciones. Se mide en cada escalón (`RAMTOP`).
- **8 ventanas** como máximo (`MAXWIN 8`).
- Pruebas **solo en el emulador (sQLux bajo MCP)**, se asume equivalente al
  hardware real (incluida la QIMI: `mouse_move`/`mouse_buttons` del MCP).
- Pendientes de decidir sobre la marcha (propuesta entre paréntesis): formato de
  pantalla fase 1 (ambos planos, `MGRPLANES` configurable), `select()` (shim en
  libc primero), fuentes iniciales (`apeaus-8x8`, `cp850-8x8`, `courier-7x10`,
  `vga-rom-8x8` + una 6x8 propia).

## 14. Resultados de la fase 0 (inventario, 2026-12-22)

Método: `m68k-linux-gnu-gcc -m68000 -mshort -std=gnu89 -nostdinc -U__STDC__
-I src/include -I mgr/usr/include -D_MINIX -D_POSIX_SOURCE` (mismos flags que
`ql/build_cmds.sh`) sobre los 46 `.c` del servidor, `libbitblit/{bitmap,sunmono,
blit}` y `libmgr`, con cabeceras "stub" solo para el estudio (en el scratchpad).
Es solo análisis; no se ha modificado nada.

### 14.1 Cabeceras que faltan en `src/include`

| Cabecera | Usos | Qué hacer |
|---|---|---|
| `sys/time.h` | 13 | crear: `struct timeval`, `fd_set`+`FD_*`, `select`, `gettimeofday`, `itimerval` |
| `sys/ioctl.h` | 6 | crear (incluir `sgtty.h`/`termios.h`) |
| `sys/file.h` | 3 | crear (`O_*`, `FNDELAY` → `fcntl.h`) |
| `malloc.h`, `getopt.h` | 2+2 | crear (reexportan `stdlib.h`/`unistd.h`) |
| `sys/signal.h`, `sys/resource.h`, `sys/param.h`, `sys/mman.h`, `sysexits.h`, `poll.h`, `netdb.h` | 1 c/u | quitar el `#include` en `mgr/` o stub (solo en rutas Linux/FreeBSD/copyright/login) |
| `sundev/*`, `sun/fbio.h`, `pixrect/*` | 2/1/1 | solo libbitblit sunmono/pixrect: no se usan |

Otros fallos al compilar: `NSIG` no definido (`getshell.c`, y `mgr.c` define
`NSIG 32` a mano), `EWOULDBLOCK`, `O_NDELAY` (usar `O_NONBLOCK`), `OXTABS`,
`c_line` en `struct termios`, `ut_host` en `struct utmp`, `abs`/`abort` sin
`stdlib.h`, y choque de macros `ECHO`/`Bxxx`/`NULL` entre `sgtty.h` y `termios.h`
(ambos incluidos). `proto.h` redeclara `ioctl`, `fprintf`, `fread`... y choca con
los prototipos de Minix (hay que quitar la sección `#ifndef __FreeBSD__`).

### 14.2 Funciones que faltan en la libc de Minix/QL

| Función | Usada en | Solución |
|---|---|---|
| `select`, `gettimeofday`, `usleep` | mgr.c, mouse_get.c, libmgr | shim (§7.2) |
| `tcgetattr`, `tcsetattr`, `cfsetispeed/ospeed` | set_mode.c, mouse.c, libmgr | Minix 1.5 solo tiene los prototipos: implementar sobre `TIOCGETP/SETP` (ioctl sgtty) o reescribir `set_mode.c` con sgtty |
| `waitpid`, `wait3`, `WNOHANG` | mgr.c, destroy.c, popen.c | `WNOHANG` está definido pero MM no lo implementa (solo `wait`): hacer `wait` bloqueante desde el lanzador `mgrspawn` o añadir `WNOHANG` a MM |
| `setsid`, `killpg`, `setreuid`, `setregid`, `fchmod`, `fchown`, `getdtablesize`, `gethostname`, `strcasecmp`, `setitimer`, `sigprocmask`, `crypt` | getshell.c, destroy.c, subs.c, kbd.c, popen.c, mouse.c, get_info.c | stubs/equivalentes en `ql/mgr/compat` (`setitimer` → `alarm`, `killpg` → `kill(-pgrp)`/`kill`, el resto no-op) |
| utmp (`setutent`, `pututline`...) | utmp.c | `-DWHO` fuera (sin utmp) |

**No hay `SIGCHLD`** (signal.h lo define como 17 pero `_NSIG` es 16 y MM no lo
envía), así que el servidor tiene que detectar el fin de una ventana por EOF/EIO
del pty (§7, §8).

### 14.3 Ficheros generados por el build original

`icon_server.h/.c` (de `usr/icon/server/*` con `tools/bitmaptoc`), `default_font.h`
(`tools/fonttoc`, fuente por defecto `gacha-8x16`: **cambiar a una 8x8**) y
`version.h`. Se generan en el host (`tools/` compila en Linux) y se añaden al build.
Faltaba también `mouse_arrow`/`mouse_cup`/`mouse_box`/`mouse_bull` que salen de
esos iconos.

### 14.4 Riesgos de 16 bits (`-mshort`) detectados

- `bit_alloc` guarda `size = bit_size(...)` en `int`: un bitmap 1 bpp de 512×256 son
  16 KB (cabe), pero con `depth` 2 serían 32 KB (**desbordaría** el límite de
  32767): al llegar al color (fase 9) `bit_size`/`bit_alloc` pasan a `long`.
- `DATA` en sunmono es `unsigned long` (`LOGBITS 5`): para la pantalla QL (byte
  = 8 píxeles por plano) hay que definir `DATA` y `LOGBITS` nuevos (probable
  `unsigned char`/`short` con `LOGBITS 3`/`4`) y revisar `bit_blit.C` (520 líneas,
  plantillas con `BITS`).
- `put_window.c`: `malloc(W(esc)[cnt]+1)` y otros con `int`: valores < 32 KB,
  sin problema; no se encontraron `shift`/overflow constantes con
  `-Wall -Woverflow` (solo avisos de signo de punteros).
- `MAXWIN` 24 → 8; `MAXBUF`/`MAXSHELL` (buffers por ventana) a revisar para RAM.
- Compilan sin errores propios (solo por cabeceras que faltan): `libbitblit/bitmap`,
  todo `libmgr` salvo `hfont.c` (`HFONTDIR`), `m_bitc_send.c` (`_IOFBF`) y
  `m_getevent.c` (`fd_set`).

### 14.5 Conclusión de la fase 0

No hay bloqueos nuevos. La parte de compilación es **pequeña**: unas 8 cabeceras
nuevas, ~20 funciones de compatibilidad (la mayoría stubs), regenerar los iconos y
la fuente por defecto, y limpiar `proto.h`/`mgr.c`. Lo costoso sigue siendo lo
previsto: ptys + `select` (fase 4), `libbitblit/ql` (fase 2), ratón (fase 3).
Lo único nuevo es que **MM no tiene `SIGCHLD` ni `WNOHANG`** y la libc **no tiene
termios real** (hay que implementarlo sobre sgtty, o tocar `set_mode.c`), lo que
añade un par de tareas a la fase 4/5.

### 14.6 Corrección tras revisar el resto del repositorio

`src/include` no es todo lo que hay: **`ql/games/compat/`** (port de BSDGames) ya
implementa casi toda la capa de compatibilidad de §14.1/§14.2: `sys/ioctl.h`,
`sys/time.h`, `sys/file.h`, `poll.h`, `gettimeofday` (resolución 1/50 s), `usleep`,
`poll()` sobre stdin, `waitpid`, `tcgetattr/tcsetattr/cf*speed`, `strcasecmp`,
`setreuid/setregid`, `strdup`, `uname`... y `libgames.a` (`build_games.sh`). El
cambio 64/85 columnas **no** usa ioctl: es la secuencia `ESC [ ? 3 h/l` (comando
`cols`). El RTC (`/dev/rtc`) no aporta `gettimeofday` hoy, que sigue basado en
ticks. Plan: reutilizar/generalizar esa compat (moverla a `ql/lib` o enlazar
`libgames.a`) en lugar de escribir otra; falta solo `select`, `setitimer`,
`killpg`, `setsid` y `WNOHANG`/`SIGCHLD` real.

## 15. Estado de las fases

- **Fase 0**: hecha (§14).
- **Fase 1: hecha (2026-12-22).** `/dev/vdu` (major 11, `qlio.c`; `dmap` y `nodes.txt`)
  con protocolo de texto como `qlctl`/`rtc`, no ioctl (FS solo enruta ioctl a
  ttys): lectura = `row= col= base= stride= width= height= planes= mode= gfx=`,
  escritura `graphics`/`text`. `vdu_gfx` en `qlvdu.c`: `out_char`/`vducursor` no
  dibujan; al volver se borra la pantalla y el cursor de texto vuelve donde
  estaba. Restauración automática al cerrar el último descriptor
  (`ql_close` → `do_close`) y en `panic()`. Probado en sQLux con `vdutest` y
  `vdutest die` (el proceso termina sin restaurar): el patrón se dibuja
  directamente en `0x20000` sin interferencia de la consola y la consola
  vuelve sola. Nota: la salida descartada en modo gráfico se pierde (no hay
  anillo de mensajes).
  - Trampa `-mshort` encontrada en mi propio código del kernel: `p[-1]` (y
    `*--p = c; p++`, que gcc pliega a lo mismo) escribe en `p+65535`; usar un
    terminador explícito (`putkv(..., term)`).

- **Fase 2: hecha (2026-12-22).** `mgr/src/src/libbitblit/ql/`: `ql.h`, `ql.c`
  (`bit_initscreen` abre `/dev/vdu`; `MGRPLANES=g|r|gr` elige planos),
  `bit_blit.c`, `bit_line.c`, `bit_point.c`, `bit_on.c`, `bit_bytescr.c`,
  `bit_destroy.c`. Diseño: `DATA` = `unsigned short`; bitmaps en memoria de
  1 bpp, MSB a la izquierda, filas a 16 bits; la pantalla se presenta como
  profundidad 1 (stride 128, 2 bytes por grupo de 8 píxeles: verde, rojo).
  Un único núcleo por bytes con `step` 1 (memoria) o 2 (pantalla), 16 funciones
  generadas por macro (una por operación), recorte en `long`, solapamiento
  (misma `data`) resuelto eligiendo dirección de filas/bytes. Fuente NULL =
  unos. Escritura en ambos planos (`gr`) o en uno. Otros cambios compartidos:
  `bit_alloc` rechaza tamaños > 32767; `seqbitmap/bit_load.c`/`bit_save.c`
  (`<string.h>`) y `tools/fonttoc.c` (`<stdlib.h>`). `bit_point` cambia `>` por
  `>=` en el límite. Herramientas `bitmaptoc`/`fonttoc` compilan en el host con
  el mismo formato.
  Pruebas: `ql/test_bitblit.sh [iter [semilla]]` (host, ASAN/UBSAN) y el mismo
  `test_bitblit.c` en Minix (`ql/build_mgrlib.sh`, `build/bin/test_bitblit`):
  modelo píxel a píxel, 16 operaciones, sub-bitmaps, recorte, solapamiento,
  tres selecciones de planos, canarios de memoria; 6 mutaciones introducidas
  a propósito son detectadas. `build/bin/blitdemo` dibuja en la pantalla real
  (comprobado visualmente por captura). Pendiente de medir: velocidad de
  `bit_blit` y scroll (fase 7 si hace falta ensamblador).

- **Fase 3: hecha (2026-12-22).** `/dev/mouse` (major 12, `qlio.c` `do_mouse`,
  `dmap`, `nodes.txt`). Rutina de interrupción externa `mouserr` en `qlmpx.s`
  (alta con `MT.LXINT` = `$1A`, baja con `MT.RXINT` = `$1B`, vía `qd_lxint`/`qd_rxint`
  en `qlqdos.c`; bloque de enlace `mlink`): lee `$1BFBC`/`$1BF9C`, acusa con una
  lectura de `$1BFBE` y mete eventos (dx, dy, botones) en un anillo de 128
  entradas; si se llena suma los pasos al último evento (saturando a 127).
  **Hallazgos:** (1) la QIMI no genera ninguna interrupción hasta el primer
  acceso a `$1BFBE`, así que el alta hace un acuse previo; (2) no hay
  interrupción por botones, se muestrean en cada lectura; (3) `read` nunca
  bloquea: sin datos devuelve `EAGAIN` (FS no enruta `ioctl`/`select` a
  dispositivos que no son tty, así que `FIONREAD` no existe; el shim de
  `select()` de la fase 4 sondeará). Se alta al primer acceso y se retira en el
  último `close` (`do_close`). Paquetes de 3 bytes estilo Mouse Systems
  (`0x80 | izq suelto?4 | der suelto?1 | 2`, dx, dy con dy>0 = arriba).
  Prueba: `ql/test/mousetest.c` con `ql/mouse.ini` (`MOUSE = QIMI`) y
  `mouse_move`/`mouse_buttons` del MCP de sQLux: (10,-5) → `10 5`; ráfaga de
  (-300,+200) llega casi entera (el emulador acumula como máximo 255 pasos y el
  anillo + fusión guardan ~254); botón izq, izq+der y soltar → paquetes
  correctos.

- **Fase 4: hecha (2026-12-23).** ptys, `FIONREAD`, `setsid` y `select()`.
  - **ptys** en `src/kernel/tty.c` (sección final, `#if MACHINE == QL`): 8 esclavos
    = líneas de `tty_struct` `PTY0+i` (`/dev/ttypN`, major 4, minors 3..10) con la
    disciplina de línea normal; 8 maestros = major 13, minors 32..39
    (`/dev/ptypN`), atendidos por la misma tarea TTY. Salida del esclavo → anillo
    de 1 KB → lectura del maestro (bloqueante, o `EAGAIN` con `O_NONBLOCK`);
    escritura del maestro → anillo de 512 B → `in_char()` del esclavo. Regla
    descubierta: la tarea no puede enviar un `REVIVE` a FS mientras atiende una
    petición de FS (FS lo tomaría por la respuesta), así que las peticiones solo
    mueven datos y llaman a `interrupt(TTY)`, y `pty_service()` (en `do_int`) hace
    los despertares. EOF en el maestro cuando se cierra el último descriptor del
    esclavo; al cerrar el maestro, SIGHUP al grupo del esclavo y el estado se
    reinicia. Para esto FS llama a `ql_close` también en el major 4 y en el 13.
  - **`setsid()`** (llamada 62, `mm/getset.c`, `fs/misc.c`, `lib/posix/setsid.c`):
    nuevo grupo (pgrp = pid) y sin tty de control; el siguiente `open` de un
    esclavo lo hace tty de control y las señales de teclado (DEL, `^\`) llegan a
    su grupo.
  - **`FIONREAD`** (`sgtty.h`, `lib/other/ioctl.c`): ttys, ptys (el maestro da 1 si
    el esclavo se fue, para que `read` dé EOF) y `/dev/mouse` (FS pasa ahora el
    dispositivo completo en `TTY_LINE` a la tarea FLOPPY).
  - **`select()`**: `ql/mgr/compat/select.c` (+ `sys/select.h`, `sys/time.h`): sondea
    con `FIONREAD` hasta que algo esté listo; ficheros y tuberías (ioctl falla)
    cuentan como listos. Es espera activa (no hay sleeps sub-segundo en Minix 1.5);
    queda para la fase 7 una espera de kernel si el consumo de CPU molesta.
  - **Coste de memoria:** +30 KB de kernel (8 × `tty_struct` + colas); `NR_PTYS`
    en `tty.h` lo ajusta.
  - **Pruebas** (`ptytest [vi]`, `ql/build_mgrlib.sh`): select con timeout, FIONREAD,
    `sh` en un pty (eco, salida, `ls`), DEL mata `sleep` y el shell sigue, EOF tras
    `exit`, y con `vi` (elvis, `TERM=ansi80`): dibuja y guarda el texto. 0 fallos.
  - **No hecho** (pasa a la fase 5 si hace falta): `SIGCHLD`/`WNOHANG`, `killpg`
    (el fin de una ventana se detecta por EOF del maestro; para matar el grupo
    sirve `kill(0,..)` desde un proceso del grupo o `kill(pid)` del líder).

### Fase 5 (hecha): servidor mínimo

- `ql/build_mgr.sh` genera `build/bin/mgr` (~150 KB; text 101 KB, data 44 KB, bss 10 KB, heap `-s 0x14000`). Fuentes de `mgr/` adaptadas con `#ifdef QLMINIX` (set_mode.c sgtty, put_window.c sin TIOCSWINSZ, mouse.c paquetes QIMI de 3 bytes, mgr.c EOF del pty = ventana muerta). Compatibilidad en `ql/mgr/compat/` (select, killpg, usleep, putenv, vfork...).
- `src/`: MM `WNOHANG` en `wait`, `waitpid()` en libc, `kill(-pgrp)` para killpg, `setsid()`; `tty.c` envía SIGHUP al cerrar el master.
- Arranque de prueba: `HOME=/ mgr -s /etc/mgrrc` (`ql/rootfs/etc/mgrrc`: una ventana + `sh`). Probado en sQLux: copyright, ventana con prompt de `sh`, eco y comandos, cursor que sigue al ratón QIMI, `exit` en la ventana devuelve la consola de texto.
- Ayudas de prueba: `MGRQUIT=1` (sale al cerrar la última ventana), `MGRDEBUG=1`.
- Heap pequeño (0x3000) falla con "Not enough core" al abrir la pantalla.
- Pendiente: medir memoria con varias ventanas (fork copia todo el proceso, sin MMU), coste de la espera activa de `select`, fuente 8x8 por defecto.

### Fase 6 (hecha): funcionalidad

- **Varias ventanas** (`MAXWIN` 8): `/etc/mgrrc2` abre dos; el clic con el botón izquierdo sobre una ventana la trae al frente y le da el foco; cada una con su `sh` y su pty. El botón izquierdo sobre el fondo abre el menú del sistema (`new window / redraw / quit`).
- **`mgrstart`** (`ql/mgr/compat/mgrstart.c`): sin MMU `fork()` copia todo el servidor (≈190 KB) por cada ventana. `mgrstart` bifurca primero (proceso de 20 KB), el hijo queda como *spawner* que lanza los shells (petición por pipe: tty + argv; respuesta: pid) y el padre hace `exec` de `/usr/bin/mgr`. `getshell.c` usa el spawner (`#ifdef QLMINIX`). Uso: `exec mgrstart` (sin argumentos = `mgr -s /etc/mgrrc`, `HOME=/`). Con `exec` el shell de login libera sus 53 KB.
- **Master de pty exclusivo**: dos ventanas compartían `ptyp0` porque abrir el master no fallaba. FS pasa ahora cada apertura de la major 13 al TTY (`pty_open`, `TTY_OPEN`) y una segunda apertura devuelve `EBUSY`.
- `mgr.c`: `read` del pty con `EAGAIN`/`EINTR` ya no mata la ventana; `mouse.c`: la lectura de paquetes espera (select) cuando no hay ninguno, necesario en los menús (`menu_get` espera bloqueando).
- **libmgr y clientes**: `ql/build_mgrclients.sh` genera `build/mgr/libmgr.a` y los clientes `grid bounce hilbert cycle walk show set_console`; `qltermios.c` da `tcgetattr/tcsetattr` sobre sgtty y `qlcompat.c` `setvbuf`. Probado: `grid` dibuja la cuadrícula en la ventana.
- **TERM=mgr**: entrada `mgr` (60x24) en `/etc/termcap`; `elvis` funciona dentro de una ventana (texto, `~`, cursor). Pendiente: el cursor tras `Esc` aparecía en otra línea (revisar `cm=\E%r%d,%dM`).
- **/usr/mgr** (`mkusr.sh`): fuentes (apeaus-8x8, sail6x8, tiny4x7, vga-rom-8x8, cp850-8x8, is8859-1-8x8, apeaus-8x14), iconos y menús.
- **Memoria** (RAM libre ≈512 KB con 917 KB): `-s 0x14000` (80 KB) era demasiado; con `MGRHEAP=0x8000` (ahora 0xC000) el servidor ocupa unos 190 KB. Con servidor + spawner + 1 `sh` quedan ≈250 KB libres: `elvis` (155 KB) cabe solo si el shell de login se sustituye con `exec`. En el escalón de 640 KB no cabría ni el servidor: reducir en la fase 7 (heap real, iconos compilados, ventanas más pequeñas).
- No probado por script: crear una ventana barriendo un rectángulo con el menú (el rectángulo elástico se dibuja; la ventana pedida era demasiado pequeña).

### Fase 7 (hecha, 2026-12-23): rendimiento y memoria

- **Medidas** (`blitbench`, sQLux `SPEED = 1.0`; incluyen ~0,66 ms de sobrecarga fija): scroll de 8 filas de una ventana de 480x192: 482 / 1244 ms (`bit_bytescroll` / `bit_blit`) -> ~102 ms; borrar la ventana 592 -> 60 ms; carácter 8x8 alineado 4,0 -> 1,6 ms, desplazado 7,2 -> 1,9 ms. Sin acelerar: cursor 16x16 (11 ms) y copia desplazada pantalla a pantalla (74 ms).
- **Ensamblador** (`libbitblit/ql/ql_asm.s`, `-DQL_ASM`): `ql_copyrows` / `ql_fillrows` con `movem`; `bit_blit` los usa para SRC/CLR/SET sin desplazamiento (los bytes de borde por el código general) y `bit_bytescroll` también. `bit_blit` procesa las filas por trozos de 64 bytes con un búfer de fuente, sin multiplicaciones largas, y tiene una ruta rápida para un carácter (<= 8 píxeles, memoria -> pantalla). El test del host (`test_bitblit.sh`, con `ql_asmhost.c` como versión en C de las rutinas y casos "tipo carácter") y el de Minix (11250 comprobaciones) pasan; las mutaciones se detectan.
- **`select` sin espera activa**: MM acepta `alarm(0x8000 | n)` = dormir n ticks (alarma y pausa en un solo paso, sin carrera). `select()` y `usleep()` de `ql/mgr/compat` duermen 1 tick por vuelta; Minix 1.5 reinicia el manejador tras cada señal, por lo que se reinstala cada vez. CPU de `mgr` en reposo: 0:38 -> 0:00.
- **Memoria**: heap real de `mgr` ~14 KB con 2 ventanas; `MGRHEAP` por defecto 0x8000 (heap + pila; con 0x6000 se pisa la memoria de los procesos vecinos y los shells mueren con "Illegal instruction", sin MMU). La pantalla de inicio con el globo (40 KB de datos) se sustituye por el aviso de copyright de Bellcore dibujado como texto (`mgr/src/src/mgr/qlcopyright.c`): datos 44 -> 4 KB, binario 150 -> 111 KB (total en memoria ~140 KB).
- **6x8 / 85 columnas**: `font 1 sail6x8` + `window 0 0 85c 30c 1` (`/etc/mgrrc6`) da una ventana de 85 columnas; funciona; termcap `mgr85` (`TERM=mgr85`; `elvis` sin probar con 85 columnas).
- **Cursor del ratón**: `proc_mouse` (`mgr.c`) borra y redibuja el cursor una sola vez por ráfaga de paquetes sin cambio de botones (antes, una vez por paquete: 4 blits de 16x16 cada vez). Probado: 60 paquetes seguidos, sin rastros.
- **Escalón de 640 KB: no cabe**. Con `RAMTOP=640` Minix arranca con Memory=527K, MINIX=399K y Free=128K; el servidor `mgr` ocupa ~148 KB en memoria (111 KB de fichero + heap/pila 32 KB), así que `mgrstart` no arranca ni con una ventana. Bajar el heap no basta (con 0x6000 ya hay corrupción) y la caché del FS son solo 48 bloques. En 640 KB queda el modo texto; el entorno gráfico requiere el escalón de 896 KB o más.
- Pendiente (hecho después en la fase 9): copia desplazada pantalla a pantalla (74 ms para 100x50), y cursor 16x16.

### Fase 8 (hecha, 2026-12-23): integración

- `ql/build_usr.sh` llama a `build_mgr.sh`, `build_mgrlib.sh` y `build_mgrclients.sh`; `mkusr.sh` instala `/usr/mgr` (fuentes, iconos, menús) y `mgr`, `mgrstart` y los clientes van a `/usr/bin`; `/etc/mgrrc*` y el termcap (`mgr`, `mgr85`) vienen de `ql/rootfs`.
- `build/minix.win` regenerada (`./mkwin 16 2 12`) y probada: arranca, `mgrstart` abre la ventana, `ls /bin` y el ratón funcionan. `ql/minixmgr.ini` arranca esa imagen con QIMI.
- Documentación: sección MGR del README, página `man mgr` (`ql/doc/man/mgr.txt`) y este plan. El comando se llama `mgrstart` (no `startmgr`).
- El disco de 720 KB no incluye MGR (decisión del usuario: solo imágenes de disco duro).

### Después de la fase 8: clientes y errores de 16 bits

- Nuevos clientes compilados (`build_mgrclients.sh`): `mgreyes`, `grav`, `oclose`, `stringart`, `rotate`, `zoom` (este con `vfprintf`/`doprintf` de `ql/lib`, solo enlazado en `zoom`). Cada ventana arranca `/bin/login` (`MGRSHELL` lo cambia) y `login` conserva el `TERM` recibido.
- `mgreyes` salía en blanco por **dos causas**: (1) el heap de `mgr` (0x8000) se agotaba al reservar el bitmap de 240x192 (5760 bytes): `bit_alloc` devolvía NULL y una copia con origen NULL rellena de unos; ahora `MGRHEAP` es **0xC000**; (2) `m_getevent` calculaba `(timeout%1000)*1000` en 16 bits (100 ms desbordaba), `select` lo tomaba por "sin límite" y el cliente se bloqueaba; corregido con `long` (también en `is_mgr_term.c`, `kbd.c`, y `select()` trata un tiempo negativo como 0). `mgreyes` ya sigue al ratón.
- `Scalex/Scaley/Scalexy` de `window.h` multiplicaban en `int` (16 bits) antes de dividir por `GMAX`: ahora en `long`.
- Comprobados en el emulador: `grav` (pelotas rebotando; no termina nunca, `q` no lo cierra), `oclose` (muestra el texto), `rotate` (genera el fichero) y `zoom` (barra de herramientas y celda bajo el puntero; no probado con un icono real). `stringart` mostraba la ventana negra por otro error de 16 bits (`(function[i][m]-RAWMIN)*xscale/rscale` en `int`: 20000*999): corregido con `long`, ahora dibuja las cuerdas.

### Fase 9 (parcial, 2026-12-23): ratones, cursor y copia desplazada

- **Ratones** (el kernel lleva los tres; la misma imagen sirve para todos): `/dev/mouse` (menor 0, QIMI, interrupción `mouserr`), `/dev/qimsi` (menor 1, QIMSI en el puerto de ROM `$FED0-$FEDF`, **por sondeo**: `qimsi_poll` lee los paquetes PS/2 de 3 o 4 bytes cuando se lee o se sondea el dispositivo; el resto del paquete se espera ~1 ms por byte como mucho) y `/dev/thor` (menor 2, PIA MC6821 en `$FE040`, interrupción `thorerr` por la misma interrupción externa: CRA bit 7/6 = pulso X/Y, PA6/PA7 = sentido, PA3/PA4 = botones izquierdo/derecho; **supuestos**: flanco de subida y esos botones). Los tres comparten el anillo de 512 bytes y el mismo formato de paquete; solo el elegido se activa (un `open` de otro menor da `EBUSY`). Coste: kernel 42072 -> 42840 bytes. Con Thor el emulador exige `RAMTOP` < 1016 (se prueba con 896).
- **Elección en mgr**: `-M tipo` o `MGRMOUSE=tipo` (`qimi`, `qimsi`, `thor`, o un protocolo serie de MGR: `microsoft`, `mousesystems3`, `mousesystems5`, `mmseries`, `logitech`), `-m dispositivo`. `ms_device()` (mouse.c) da el dispositivo del tipo; el serie usa `/dev/tty1` con `sgtty` (1200 baudios, RAW, ODDP para MM/Logitech) y el analizador de bytes original. `mgrstart` añade `-s /etc/mgrrc` salvo que se dé `-s` o `-x` (antes solo sin argumentos).
- **Pruebas**: `mousetest 12 <dispositivo>` con los tres da lo mismo (movimiento y botones, suma 20 -30); en mgr los tres mueven el puntero y el botón izquierdo abre el menú; el serie se probó con `SER1 = /dev/pts/N` y un programa que escribe paquetes Mouse Systems (puntero y menú). No hay hardware real.
- **Cursor** (`libbitblit/ql/bit_cursor.c`, `MOUSE_ON/OFF` de `defs.h`): guarda/restaura 16x3 palabras de pantalla y dibuja imagen y máscara desplazadas sin pasar por `bit_blit`. Pasa por el general si el puntero cae parcialmente fuera, no son los dos planos o el icono no es de 16x32. Medido: subir+bajar el puntero 39,6 -> 4,2 ms. Test `test_cursor` en `test_bitblit` (host y Minix).
- **Copia desplazada** (`ql_shiftrows`, `ql_asm.s`): SRC a pantalla con desplazamiento de 1..7 píxeles; con origen y destino en las mismas filas (destino a la derecha) copia antes la fila origen a un búfer. Medido (copia de 100x50): 74 -> 29,8 ms (mismas filas) y 25,6 ms (filas distintas). El test del host y el de Minix cubren la rutina.
- **Dos errores encontrados por los tests**: (1) el test del cursor en Minix falló donde el del host pasaba: `ip[0] << 8` en `int` de 16 bits desborda con bytes >= 0x80 (corregido con `unsigned long`; los tests de host con `int` de 32 bits no ven esta clase de error, hace falta la ejecución en Minix); (2) un error **anterior** de `bit_blit` (el atajo sin desplazamiento hace primero las columnas parciales de los bordes y luego el centro; con origen y destino en el mismo bitmap y columnas distintas el borde escrito antes destruye bytes que el centro aún debe leer): ahora esos casos van a la ruta general (los movimientos verticales en las mismas columnas siguen por el atajo). Apareció al cambiar la secuencia aleatoria del test.
- **`stringart`** y **`mgr85`**: `elvis` no sigue `tc=` en termcap, así que `mgr85` es ahora una copia completa de `mgr` (con `up=`); `elvis` funciona en la ventana de 85 columnas.

## 16. Siguiente paso

Fases 0-8 hechas y de la 9 los ratones, el cursor y la copia desplazada. Quedan el color y la
prueba en un QL real.

Después (2026-12-27): `mgrstart` anota en `utmp`/`wtmp` la salida de las ventanas y recoge los
procesos terminados. Antes quedaban `<defunct>`: una señal no interrumpe a un proceso
bloqueado en una tubería (`do_unpause` de `src/fs/pipe.c`), así que ahora lee con `O_NONBLOCK`.

## 17. Clientes: incluidos y excluidos (2026-12-28)

La tabla está en `ALL` de `ql/build_mgrclients.sh` (`DIR/FUENTE[+FUENTE][:NOMBRE[:HEAP]]`).
Uso de cada uno: `man mgrclients`, `man mgrtools`, `man mgricons`. Probados en sQLux con
`RAMTOP` 1984, `SPEED` 2, QIMI y Minerva; `mgreyes` y el arranque también con `RAMTOP` 1024
y con la ROM JS. No hay prueba en un QL real.

### 17.1 Incluidos

- **Demos y relojes**: bounce grid hilbert cycle walk mgreyes ak_eyes grav stringart ico
  mphoon clock clock2 clock3 mclock mgrsclock. **Juego**: mgrbd (Boulder Dash).
- **Ventanas y menús**: mnew mvi mless close oclose resetwin startup window_print mgrmode
  setname ify menu set_termcap ismgrterm nonmgrterm set_console mgrcut hpmgr mgrlock; scripts
  bury cursor font loadfont shape showfont square.
- **Correo**: mgrbiff mgrmail iconmail (miran `/usr/spool/mail/$USER`).
- **Iconos, mapas de bits, fuentes**: show rotate zoom browse pilot mgrview screendump snap
  mgrmag squeeze unsqueeze mgrplot mgrsketch pbmrawtomgr pgmrawtomgr ppmrawtomgr bdftomgr
  mgrfont2vga vgafont2mgr text2font font2text fontinfo mgrshowfont; impresora: epsfilter
  tjfilter hp_raster lasergrafix.
- **Pruebas** (`/usr/mgr/tests`): event half many spot test_menu trans.

Diferencias con el original:

- `cut` se llama **`mgrcut`** (Minix ya tiene `cut`); sin argumentos añade a `cut.out` (el
  original llamaba a `hm`, que no existe aquí).
- `menu` era un script de `awk`: ahora es C (`ql/mgr/compat/menu.c`), con las mismas opciones.
- `mphoon` lleva solo la luna pequeña, reducida a la mitad (240x194, `qlmoon.c`).
- `mless` espera un Return al final: `more` termina solo y la ventana se iba con él.
- `mgrlock` acepta un Return si el usuario no tiene contraseña.
- `snap` imprime con `epsfilter | lpr`. Su icono se quedaba en negro después del primer clic:
  cambiar el vídeo inverso (`M_WOB`) borra la ventana y nadie volvía a dibujarlo (fallo del
  original). Ahora `inverse()` lo dibuja tras cada cambio, invertido mientras dura `review`.
- Las fuentes de `mgrbd` (xbd) **no se tocan**: su README prohíbe distribuir versiones
  modificadas. Todo se hace fuera (opciones del compilador, `compat`, iconos reducidos de
  18x12 a 14x9 por `ql/tools/mgrscale.py` al hacer la imagen).

Comprobados solo en parte: `window_print` y los filtros de impresora (sin impresora; se miró
la salida), los avisos de correo nuevo, `mgrview` (solo la ayuda), `set_console` (solo que
termina bien).

### 17.2 Excluidos

| Programa | Motivo |
|---|---|
| `chess` | es solo la ventana de `/usr/games/chess`, que Minix no tiene |
| `maze` | juego en red (UDP): no hay red |
| `Mtx`, `mgrload`, `MDmgrload`, `Rmgr` | conexiones remotas o carga de máquinas en red; estadísticas de kernels BSD/SunOS |
| `Sun/*` | hardware y kernel de SunOS |
| `Vcr` | mando del reproductor de películas y audio de Sun, ventana de 900 puntos |
| `movie/*`, `Movie/*`, `fade` | necesitan un servidor con la opción `MOVIE` y sus grabaciones (megabytes) |
| `mgrmsgs`, `iconmsgs` | avisan de mensajes del `msgs` de BSD, que no existe |
| `omgrmail` | versión antigua de `mgrmail` |
| `Msg` (`do`, `client`, `menus`, `send`) | demo de mensajes con alias de csh; `do` es palabra reservada de sh |
| `colormap`, `setcolormap2`, `set_colormap`, `invert_color`, script `color` | color: el servidor del QL es monocromo y no hay paleta |
| `dmgr`, `gropbm`, `fontview`, `table`, `widths` | necesitan ditroff o groff |
| `texmgr` | visor de DVI: falta TeX (y `dvistuff.h` en las fuentes) |
| `pgs` | necesita Ghostscript |
| `pbm/*` | necesita la biblioteca de pbmplus; se incluyen los tres `p?mrawtomgr`, que no la usan |
| `xbde` | editor de niveles de `mgrbd` para X11 |
| `Ft2fnt` | fuentes del Unix PC de AT&T |
| `ascfnt`, `fntasc` | formato antiguo de 16 bits, que este servidor no carga; para el actual están `font2text` y `text2font` |
| `xbm2mgricon` | no convierte nada: es un ejemplo que siempre escribe el mismo icono |
| `vgamisc`, `libcoh` | otros sistemas (Linux con VGA, Coherent) |
| tests `hfont`, `test_rop` | pensados para una pantalla de unos 1000 puntos |
| script `c_menu` | depende de `awk` y del formato de errores de otro compilador |
| `Nethack.sh` | no hay Nethack |
| `calctool` | no venía en la distribución de MGR (el HOWTO lo cita como programa aparte); pendiente, ver `ql/doc/TODO.md` |
| `bitmaptoc`, `fonttoc` | herramientas de compilación; no se estudiaron para Minix |

### 17.3 Errores corregidos y trampas

- **`mgreyes` no redibujaba al cambiar el tamaño**: el servidor agotaba su heap. Hay dos
  servidores: `/usr/mgr/mgr.big` (heap 0x30000), si hay memoria (lo mira `mgrstart` lanzando
  `memprobe`), y `/usr/bin/mgr` (0x10000).
- **El fondo no avanzaba y Ctrl+C / Ctrl+Z colgaban todo**: `kbd_takeq` dejaba a QDOS una
  cola de teclado sin ventana delante; al pulsar Ctrl+C, QDOS recorría basura. Ahora hay una
  ventana falsa y se cambia el código de cambio de cola (`SV_CQCH`). Además `do_unpause`
  mandaba el `CANCEL` a otro terminal, y `CRMOD` se perdía en la capa termios.
- **Botón central**: `EMUMIDMSBUT` no estaba activado; con un ratón de dos botones los menús
  de los programas eran inalcanzables. Ahora los dos botones a la vez son el central, aunque
  el ratón se mueva entre las dos pulsaciones.
- **DEL no terminaba los clientes** que llaman a `m_ttyset`: deja `ISIG`. Quien reciba datos
  binarios del servidor (`m_bitget`) debe quitarlo (ver `tests/trans.c`).
- **libgcc es de 68020**: las comparaciones de coma flotante llevan `bsr.l` (bus error en
  `ico`). Los clientes enlazan `ql/rt/softdf.c` antes que libgcc.
- **16 bits** (`-w` lo calla): `time()`, `popen()` y `crypt()` sin declarar devuelven `int`;
  `%d` con un `long` descoloca el resto (`m_bitld` con `B_SIZESERV`, en `mgr.h`); `500<<10`
  desborda. Los clientes se compilan ya con los prototipos de las cabeceras.
- **Señales**: `signal` de Minix solo vale una vez y stdio se queda con error tras `EINTR`:
  `qlclient.c` lo arregla para los clientes. `setitimer` es un proceso aparte
  (`/usr/mgr/itimer`): un `fork` sin `exec` obligaría a copiar la memoria en cada cambio.
- **pty**: cerrar el esclavo cuenta como colgar; no se puede abrir y cerrar "para probar"
  (`hpmgr`). `ioctl` nuevos `TIOCSTOP`/`TIOCSTART` para `tcflow` (`ify`).
- **`/dev/vdu`** lo pueden abrir a la vez el servidor y un cliente (`screendump`, `snap`,
  `mgrmag`): el cliente ve `gfx=1` y no cambia el modo.

## 18. Salvapantallas y bloqueo (2026-12-28)

- `saver()` en `qlcopyright.c`: las estrellas de `copyright.c`, con 40 en vez de 256, sin globo
  ni avisos. Unos 13 cuadros por segundo en sQLux con `SPEED` 2. Suma unos 2 KB al servidor.
- **Bloqueo**: menú del fondo, `quit`, `lock screen`. Termina con la contraseña de `/etc/passwd`
  y Return (si falla, las estrellas giran al revés); sin contraseña, con una tecla o el ratón.
- **Automático**: `MGRSAVER=N`, tras N minutos sin ratón ni teclado; apagado si no se define.
  No pide contraseña. La tecla que lo termina se descarta.
- Mientras dura, el servidor no lee las ventanas: los programas que escriben esperan.
- `save_screen()` (`do_button.c`) guarda las ventanas y libera después esa memoria; la que no
  quepa se borra y recibe `EVENT_REDRAW`.
- `VAR=x exec orden` no pasa la variable en el `sh` de Minix: hay que usar `export`.
- `rand()` da 15 bits en Minix, sin negativos: las estrellas salían en un solo cuadrante.
  Corregido también en `mgrlock`.

## 19. Botones del ratón (2027-01-01)

El **izquierdo** es siempre del programa de la ventana (botón 1 de MGR) y el **derecho**, de MGR: menú del
sistema y traer ventanas al frente. El central, o los dos a la vez, sigue siendo el botón 2. En el original, y en
las secciones anteriores de este documento, el izquierdo y el derecho están al revés.

Es el valor por defecto de `button_map` (`mouse_get.c`): los programas no cambian, porque reciben los mismos
números de botón. `map 0 1 2 3 4 5 6 7` en el fichero de arranque lo deja como en el original.
