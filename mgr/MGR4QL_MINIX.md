# MGR para Minix/QL: plan de ataque

Estado: **plan** (2026-12-22). Nada de esto está implementado todavía.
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

Con `RAMTOP` 768 puede ser justo para MGR + `sh` + un `vi`; sobre 1 MB es cómodo.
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

## 13. Decisiones que necesito de ti antes de empezar

1. **¿Autorizas cambios en `src/kernel` y `src/fs/table.c`?** (ptys en `tty.c`,
   `/dev/vdu` y `/dev/mouse` en `qlio.c`, majors nuevos en `dmap`, `FIONREAD` en tty).
   Son añadidos, no arreglos; por tu regla, pregunto antes. Alternativa: ptys y
   demás como módulo aparte en `ql/` (más código, ningún cambio en `src/`).
2. **Formato de pantalla fase 1**: ¿mono "blanco" (ambos planos), mono "verde"
   (un plano, el doble de rápido) o configurable? Propuesta: configurable, por
   defecto ambos planos.
3. **`select()`**: ¿shim en libc de entrada (propuesta) o syscall en MM/FS?
4. **¿`mgr/` se queda intacto y los cambios van en `ql/mgr/patches`** (propuesta),
   o prefieres editar `mgr/` directamente?
5. **Número de ventanas máximo** (propuesta 8) y **RAM objetivo** (768 KB o
   1 MB). Esto decide qué se recorta.
6. **Interrupción de la QIMI**: ¿tienes a mano la documentación de `MT.LXINT` o
   el código de algún driver QIMI? Si no, la fase 3 empieza con un prototipo
   aislado en `ql/phase2`.
7. **Fuentes iniciales**: propuesta = `apeaus-8x8`, `cp850-8x8`, `courier-7x10`,
   `vga-rom-8x8` + una 6x8 propia generada desde `qlfnt6.c`.
8. Hardware de prueba real: ¿QL con QIMI + Gold Card / SGC / Minerva? (determina
   qué probar fuera de sQLux).

## 14. Siguiente paso concreto

Si das el visto bueno al punto 1 y 4, empiezo por la **fase 0** (inventario de
dependencias y de errores de compilación con `-mshort`, unas horas) y por la
**fase 1** (`/dev/vdu` + apagado de la consola, que es pequeña y desbloquea todo
lo gráfico).
