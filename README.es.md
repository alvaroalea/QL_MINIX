# Minix 1.5 → Sinclair QL

[![English](https://img.shields.io/badge/Language-English-blue)](README.md)
[![Español](https://img.shields.io/badge/Language-Español-red)](README.es.md)

Base: Minix-ST 1.5 (`src/`), 68000, sin MMU. Destino: QL (68008), Gold Card,
Super Gold Card (68020), sQLux. De 640 KB a 4 MB de RAM.

**Imágenes precompiladas:** la sección Releases de este repositorio ofrece dos
imágenes listas para usar: una imagen de disquete de 720 KB con una versión
limitada del sistema y una imagen QXL.WIN de 16 MB con una distribución más
completa.


## Compilar y ejecutar

```
ql/build.sh                 # kernel + imagen + ql/disk_minix/
ql/build_usr.sh             # todos los comandos (ficheros sueltos, sh, scripts, make, elvis, kermit...) -> ql/build/bin
sqlux -f ql/minix.ini       # arranca desde flp1 = ql/disk_minix (EXEC flp1_qlboot)
ql/mkdisk.sh                # empaqueta disk_minix/ en build/minix_720.img (disquete QDOS de 720 KB)
ql/mkwin TOTAL ROOT USR     # imagen de disco duro QXL.WIN build/minix.win (tamaños en MiB)
sqlux -f ql/minixwin.ini    # arranca desde win1 = build/minix.win
```

Entra como **`root`, que no tiene contraseña** (a propósito: basta con escribir el nombre en
`login:` y pulsar Enter), o como `user`, contraseña `resu`.

## MGR (ventanas gráficas)

El árbol `QL_MINIX/mgr/` contiene un port del sistema de ventanas MGR (plan,
diseño y notas de cada fase en `mgr/MGR4QL_MINIX.md`). Está en la imagen
QXL.WIN (`/usr/bin/mgr`, `/usr/bin/mgrstart`, fuentes/iconos/menús en
`/usr/mgr`), no en el disquete.

Requisitos: un ratón (QIMI, QIMSI, Thor o serie, ver "Elegir el ratón"; en sQLux
`MOUSE = QIMI`, `QIMSI` o `THOR`, sin Pointer Environment) y
**al menos 896 KB de RAM** (el servidor necesita unos 164 KB; no cabe en
640 KB). Máximo 8 ventanas.

```
ql/build_usr.sh                 # también construye mgr, libbitblit, libmgr y los clientes
ql/mkwin 16 2 12                # regenera build/minix.win con MGR incluido
sqlux -f ql/minixmgr.ini        # win1 = build/minix.win, 1 MB de RAM, ratón QIMI
```

Entra como `root` y ejecuta:

```
mgrstart                        # = mgrstart mgr -s /etc/mgrrc : una ventana de 60x24 con /bin/sh
mgrstart -s /etc/mgrrc2         # dos ventanas
mgrstart -s /etc/mgrrc6         # una ventana de 85x30 con la fuente 6x8 (TERM=mgr85)
```

Cada ventana arranca `/bin/login` (con `MGRSHELL=/bin/sh` se salta, o con `shell` en el fichero de arranque); `login` conserva el `TERM` que recibe, así que sigue siendo `mgr`. `mgrstart` apaga la consola de texto (`/dev/vdu`) y la restaura cuando MGR
termina. Botón **derecho**: menú del sistema sobre el fondo (`new window`, `redraw`, `quit`) / traer
una ventana al frente; botón **izquierdo**: el del programa de la ventana; botón central: el menú
del programa (con un ratón de dos botones, como QIMI, pulsa **los dos a la vez**). El MGR original
tiene el izquierdo y el derecho al revés: `map 0 1 2 3 4 5 6 7` en el fichero de arranque.
DEL (CTRL+derecha) termina un cliente. Dentro de una ventana `TERM=mgr` (ver
`/etc/termcap`), así que `vi`/`elvis` funcionan.

Están casi todos los clientes originales que tienen sentido en un QL, unos 80: demos
(`mgreyes`, `hilbert`, `ico`, `mphoon`...), relojes, visores y editores de iconos y mapas de
bits (`browse`, `pilot`, `zoom`, `mgrsketch`), captura de pantalla (`screendump`, `snap`,
`mgrmag`), utilidades de ventanas (`mnew`, `mvi`, `mless`, `ify`, `close`), iconos de correo,
conversores de fuentes e imágenes, filtros de impresora y el juego `mgrbd`. Ver
`man mgrclients`, `man mgrtools` y `man mgricons`; los excluidos y el motivo están en la
sección 17 de `mgr/MGR4QL_MINIX.md`.

Programas de prueba:
`blitbench` (velocidad de dibujo), `test_bitblit`, `ptytest`, `mousetest`,
`vdutest`. Las pruebas de tiempos necesitan `SPEED = 1.0` (como en
`minixmgr.ini`); usa `SPEED = 0` para pruebas funcionales rápidas.

### CAD

[QL_ACad](https://github.com/alvaroalea/QL_ACad), un CAD 2D con proyecto propio, se integra como un programa
más de MGR: `ql/build_usr.sh` lo trae a `extras/cad` (`git subtree`) y lo compila, y `ql/mkwin` lo mete en la
imagen. En una ventana de MGR, `cad` abre el menú principal y `cad columbia` un dibujo de ejemplo
(`/usr/lib/cad`). **No cabe en 1 MB de RAM**; con 2 MB funciona (`sqlux -f ql/minixcad.ini`). El uso está en
[extras/cad/README.md](extras/cad/README.md). Se desarrolla allí, no aquí: ver [ql/doc/CAD.md](ql/doc/CAD.md).

### Elegir el ratón

El kernel lleva los controladores de los tres ratones del QL, así que **la misma
imagen sirve para cualquiera**; MGR elige por nombre y solo se toca el elegido
(los otros no tienen servidor de interrupción ni acceso al hardware, y comparten
el mismo anillo de 512 bytes; los tres juntos suponen unos 770 bytes de código
del kernel).

| tipo (`-M`) | hardware | dispositivo | sQLux |
|---|---|---|---|
| `qimi` (por defecto) | interfaz QJump QIMI, con interrupciones | `/dev/mouse` | `MOUSE = QIMI` |
| `qimsi` | interfaz PS/2 QIMSI en el puerto de ROM (`$FED0-$FEDF`), por sondeo | `/dev/qimsi` | `MOUSE = QIMSI` (sustituye a `ROMPORT`) |
| `thor` | puerto de ratón del CST Thor (PIA MC6821 en `$FE040`), con interrupciones | `/dev/thor` | `MOUSE = THOR` (necesita `RAMTOP` por debajo de 1016: usa 896) |
| `microsoft`, `mousesystems3`, `mousesystems5`, `mmseries`, `logitech` | ratón serie (los protocolos originales de MGR), 1200 baudios, en bruto | `/dev/tty1` (ser1; `-m /dev/tty2` para ser2) | `SER1 = <dispositivo del host>` |

```
mgrstart                          # QIMI
mgrstart -M qimsi                 # QIMSI (las opciones de mgr van tras mgrstart)
mgrstart -M thor -s /etc/mgrrc2
MGRMOUSE=qimsi mgrstart           # lo mismo con el entorno (-M tiene preferencia)
MGRSAVER=10 mgrstart              # salvapantallas (estrellas) a los 10 minutos sin uso
mgrstart -M mousesystems3         # ratón serie en ser1
mgrstart -M mousesystems3 -m /dev/tty2
```

`-m` da el dispositivo y `-M` el protocolo. Solo hay un ratón activo a la vez
(abrir otro da `EBUSY`). Las líneas serie del QL son de 8 bits: los protocolos
Mouse Systems (8 bits de datos) son los que encajan; el de Microsoft (7 bits)
se acepta pero la línea no se puede poner a 7 bits. Los ratones serie y Thor
solo se han probado en sQLux (no se conoce el cableado de los botones del Thor
ni el flanco de los pulsos: se supone izquierdo = PA3, derecho = PA4 y flanco de
subida); el QIMI es el más probado. Prueba: `mousetest [segundos [dispositivo]]`,
por ejemplo `mousetest 10 /dev/qimsi`.

## Arranque: cómo está definido

QDOS no carga nada por sí mismo: un fichero `boot` ejecuta
`EXEC <dev>_qlboot`. `qlboot` es un job QDOS normal que busca `minix_img` en
el mismo dispositivo, lo carga y reubica en el heap común y salta a él; a
partir de ahí ese job es Minix. Las opciones van en la variable de SuperBASIC
`M$`, que se define antes del EXEC:

```
10 M$="root=fm1 fm0=win1_a fm1=win1_b [imagen]"
20 EXEC flp1_qlboot
```

La variable funciona con cualquier ROM, con o sin Toolkit II. La cadena de
parámetros del EXEC (`EXEC flp1_qlboot;"..."`) ya no se lee. `M$` admite hasta
255 caracteres; si no existe o está vacía se usan los valores por defecto.

| Opción | Significado |
|---|---|
| `root=fmN` | `/dev/fmN` es el sistema de ficheros raíz (por defecto `fm0`); también `fdN` y `sdN` |
| `fmN=NOMBRE` | asocia `/dev/fmN` al fichero QDOS `NOMBRE` (N = 0..15) |
| `ram=NN` | disco RAM de NN KB, formateado y montado en `/tmp` al arrancar (por defecto 0: ninguno) |
| `NOMBRE` | cualquier cosa sin `=` es el nombre de la imagen de Minix a cargar |

Por defecto: `fm0` = `<dev>minix_root`, `fm1` = `<dev>minix_usr` (solo si ese
fichero existe), donde `<dev>` es el dispositivo en el que se encontró
`minix_img`. `mkwin` escribe el fichero `boot` y respeta `QLBOOT_ARGS`, p. ej.
`QLBOOT_ARGS='root=fm1 fm1=win1_minix_root' ql/mkwin 16 2 12`.

Cuando arranca el kernel, `/etc/rc` escribe `/etc/mtab` y monta `/dev/fm1` en
`/usr` si está asociado. Si hay disco RAM (`ram=NN`), también formatea
`/dev/ram` y lo monta en `/tmp`; su contenido se pierde al apagar. `ramsize`
muestra su tamaño. `qlboot` rechaza un tamaño que deje menos de 160 KB para
programas: con `RAMTOP` 768 el límite es de unos 90 KB; MGR y el compilador
necesitan mucha más memoria libre.

`/etc/rc` también comprueba y repara `/usr` con `fsck -a` antes de montarlo, y
lanza `update`, que hace un `sync` cada 30 segundos. El sistema de ficheros raíz
no se repara al arrancar.

**Antes de un reset o de apagar ejecuta `shutdown`** y espera a su mensaje:
Minix guarda en memoria los bloques modificados y sin él se pierden los últimos
cambios y los sistemas de ficheros pueden quedar dañados. `shutdown -f` (rápido,
solo root) crea además `/etc/nofsck`, que el siguiente arranque borra,
saltándose el `fsck`.

## Dispositivos de bloque y de control

| Dispositivo | Tipo | Major | Estado | Descripción |
|---|---|---|---|---|
| `/dev/fm0`..`fm15` | bloque | 7 | funciona | un fichero QDOS usado como sistema de ficheros Minix V1 (loopback). Funciona en emuladores; aún no se ha probado en un QL real. Lo atiende el hueco de la tarea FLOPPY (`src/kernel/qlio.c`). |
| `/dev/qlctl` | carácter | 8 | funciona | control en texto de las asociaciones fm: leer las lista, escribir `fmN NOMBRE` asocia y `fmN` desasocia (`fmap`); también tiene la geometría y el permiso de escritura de `fd` y `sd` (`dskgeom`). |
| `/dev/rtc` | carácter | 9 | funciona | el reloj del QL (QDOS `MT.RCLCK`/`MT.SCLCK`): leer da la hora como segundos Unix en decimal, escribir la fija. Lo usa `qlrtc`. |
| `/dev/qdos` | carácter | 10 | funciona | ficheros QDOS mediante llamadas QDOS (un canal a la vez, se cierra al cerrar el descriptor): escribe `r NOMBRE`, `w NOMBRE` o `d NOMBRE` para abrir y luego lee/escribe los datos (un directorio se lee como cabeceras QDOS de 64 bytes sin procesar). Lo usa `qdos`. |
| `/dev/vdu` | carácter | 11 | funciona | la pantalla para programas gráficos (MGR): leer da `row= col= base= stride= width= height= planes= mode= gfx=` (decimal; la pantalla del QL es RAM normal en `base`, 512x256, 2 planos de bits entrelazados por bytes); escribir `graphics` apaga la consola de texto y borra la pantalla, `text` la devuelve. La consola se restaura sola al cerrarse el último descriptor (también si el proceso muere) y en un pánico del kernel. Prueba: `vdutest [die]`. |
| `/dev/mouse`, `/dev/qimsi`, `/dev/thor` | carácter | 12 (menores 0, 1, 2) | funciona | los ratones del QL: QIMI (necesita `MOUSE = QIMI` en sQLux o un QIMI real, y sin Pointer Environment), QIMSI (PS/2, puerto de ROM, se lee por sondeo al leer o sondear el dispositivo) y Thor (PIA MC6821). Solo uno puede estar abierto a la vez (`EBUSY`). En QIMI y Thor el primer acceso engancha un servidor de interrupción externa (MT.LXINT), el último cierre lo quita. Las lecturas devuelven paquetes de 3 bytes estilo Mouse Systems: `0x80 \| 4 si izquierdo suelto \| 1 si derecho suelto \| 2`, dx, dy (bytes con signo, dy > 0 = arriba), con los pasos sumados hasta 127 por paquete. Una lectura sin novedades falla con `EAGAIN` (sondeo; el QIMI no genera interrupción para los botones, así que se muestrean en cada lectura). Escribe `reset` para vaciar la cola. Prueba: `mousetest [segundos [dispositivo]]`. |
| `/dev/ttypN`, `/dev/ptypN` (N = 0..7) | carácter | 4 (minors 3..10) y 13 (minors 32..39) | funciona | pseudo terminales (`NR_PTYS` en `tty.h`). El esclavo es una línea tty normal (cocinado/raw/cbreak, eco, señales DEL/`^\`, `stty`); un emulador de terminal tiene el maestro. Las lecturas del maestro bloquean, o fallan con `EAGAIN` con `O_NONBLOCK`; una lectura devuelve 0 (EOF) cuando se cierra el último descriptor del esclavo; cerrar el maestro envía SIGHUP al grupo del esclavo; un maestro solo se puede abrir una vez (la segunda apertura falla con `EBUSY`). Un proceso pasa a ser el proceso de control de un esclavo con la nueva llamada `setsid()` (llamada 62) seguida de `open()`. `ioctl(fd, FIONREAD, &n)` (nuevo, ttys, ptys y `/dev/mouse`) da los bytes que se pueden leer de golpe. `ql/mgr/compat/select.c` construye `select()` sobre ella. Prueba: `ptytest [vi]`. |
| `/dev/fd0`..`fd3` | bloque | 2 | funciona | el disquete completo de `flp1_`..`flp4_` por sectores (`*D2D` de QDOS), 720K: 80 cilindros, 2 caras, 9 sectores; solo lectura hasta `dskgeom fdN -w`. Probado con la ROM de la Trump Card en sQLux. |
| `/dev/sd0`..`sd7` | bloque | 3 | funciona | la partición QubIDE enlazada como `win1_`..`win8_` por sectores (`*W`); la geometría se lee de la cabecera de la partición en el primer acceso; solo lectura hasta `dskgeom sdN -w`. Funciona con la ROM del QubIDE y con QubATA; probado con QubIDE 1.56 y QubATA 3.11 sobre un disco IDE emulado. |

`fd` y `sd` abren la unidad QDOS en cada petición (posición del sector
`cil<<16|cabeza<<8|sector`, IO.POSAB; posición en bytes con QubATA, el kernel averigua
cuál de las dos), así que la unidad no puede tener ficheros
QDOS abiertos (si no, `EBUSY`), pero queda libre para QDOS entre medias. Una Trump
Card arrancada con un disco en la unidad 1, o un QubIDE con partición de arranque, se
hacen llamar `mdv`: también se prueba ese nombre. Necesitan el hardware de
disquete/IDE (o su emulación): los discos que sQLux asocia a ficheros del host no
tienen `*D`/`*W`. Nada de esto se ha probado aún en un QL real.

### dskgeom

```
dskgeom                      lista los dispositivos fd y sd que tienen geometría
dskgeom sd0                  lee el dispositivo y la muestra (averigua la del QubIDE)
dskgeom fd0 40 2 9 [1]       fija cilindros, caras, sectores [primer sector]
dskgeom fd0 -w  |  -r        permite / prohíbe escribir
```
Ejemplo, un sistema de ficheros Minix en un disquete: `dskgeom fd0 -w`,
`mkfs /dev/fd0 720`, `mount /dev/fd0 /mnt`. En una partición, `mkfs /dev/sd0 BLOQUES`
con el número de bloques que muestra `dskgeom sd0` en la última columna (como mucho 65535).

**`mkfs` sobre `/dev/sdN` destruye los ficheros QDOS de esa partición**: dedica una
partición solo a Minix y no escribas después ficheros QDOS en ella. `/dev/sdN` empieza
tras la cabecera y el mapa QDOS de la partición (su primer sector es la columna `first`),
así que siguen siendo válidos y se puede enlazar tras un reset; para QDOS su directorio es
basura. Con particiones grandes el driver necesita bastante memoria de QDOS para sus mapas
(unos 4 bytes por bloque), que se gasta antes de arrancar Minix y que este no puede usar. Con
bloques más grandes (`WIN_FORMAT` en QubATA) el mapa ocupa menos.

Para tener Minix dentro de ficheros QDOS usa `/dev/fmN`, en una partición que no hayas
dedicado a `/dev/sdN`: `M$="fm0=win1_minix_root fm1=win1_minix_usr"`. Pueden
compartir disco (`win1_` con ficheros y `win2_` como `/dev/sd1`). Lo escrito en `fmN` llega
al disco más o menos un segundo después: espera un momento tras `sync` antes de apagar.

`root=fdN` o `root=sdN` en las opciones de `qlboot` usa uno de ellos como raíz (con escritura).

Notas:
- `/dev/ram` existe, pero de momento su tamaño es 0.
- La raíz (`fm0` por defecto, dispositivo 0x700) no se puede reasociar; un
  dispositivo que está montado tampoco.
- `mount dev dir [-r]` monta en solo lectura con `-r`. Se pueden montar hasta 8
  sistemas de ficheros a la vez.
- Los discos antiguos que usaban `/dev/fd0`/`fd1` para los ficheros QDOS hay
  que regenerarlos (los nodos ahora son `fm`).

### fmap

```
fmap                  lista las asociaciones
fmap N FICHERO        /dev/fmN es el fichero QDOS FICHERO (p. ej. flp1_disk_img)
fmap -d N             quita la asociación
fmap -q N             sale con 0 si /dev/fmN está asociado, con 1 si no (lo usa /etc/rc)
```
`N` puede ser `N`, `fmN` o `/dev/fmN`. Ejemplo: `fmap 2 win1_data` y luego
`mount /dev/fm2 /mnt`.

## Usuarios

Minix tiene usuarios y grupos (kernel, `login`, `passwd`, `su`, `id`, `chown`,
`chgrp`). Las imágenes traen `root` (sin contraseña a propósito; `passwd` le pone una si quieres) y `user`,
contraseña `resu`, grupo `users`, directorio `/home/user`, con `/usr/games` en el `PATH`.

```
adduser [-n] [-u uid] [-g grupo] [-d home] [-s shell] [-c "nombre"] NOMBRE
deluser [-r] NOMBRE          -r: borra también su directorio
addgroup [-g gid] GRUPO      grupo nuevo;  addgroup USUARIO GRUPO: lo mete en él
delgroup GRUPO               lo borra;  delgroup USUARIO GRUPO: saca al usuario
groups [NOMBRE]              grupos de un usuario
newgrp [GRUPO]               sigue con otro grupo (un proceso solo tiene uno)
```
Los propietarios y permisos de los ficheros de las imágenes están en
`ql/rootfs/nodes.txt` y `ql/usrperms.txt` (`ruta p modo uid gid`).

`who` y `users` muestran quién está dentro (también en las ventanas de MGR) y `last` el
historial, que se guarda en `/usr/adm/wtmp`. Ese fichero solo crece: vacíalo con
`>/usr/adm/wtmp`.

## Versión del sistema (`uname`)

`uname -a` muestra `Minix ql 1.5 27Dec26 m68000 5380c223`: sistema, nodo, versión, fecha de
compilación, máquina y commit de git de las fuentes (con un `+` si tenían cambios sin
commitear). Los datos están en `minix_img` (nueva llamada al sistema 63, `uname()`), así que
son correctos aunque solo se recompile el sistema. `ql/build_sys.sh` pone la fecha y el commit.

## Tamaño de la consola (`cols`)

La consola tiene dos tamaños, que se eligen en tiempo de ejecución:

```
cols 64      64x32, fuente 8x8 (por defecto, más rápida)
cols 85      85x32, fuente 6x8 (más texto, unas 1,5 veces más lenta al dibujar)
```
`cols` solo envía `ESC [ ? 3 l` (64) o `ESC [ ? 3 h` (85) a la consola, así que
también se puede hacer con `echo` desde un script. Los programas que leen
`/etc/termcap` tienen que coincidir: `TERM=minix` para 64 columnas,
`TERM=minix85` para 85. Los juegos que quieren 80x24 (hack, atc...) se juegan
mejor con `cols 85` y `TERM=minix85`.

Fija la variable con `TERM=minix85 export TERM` (un solo comando, sin `;`). El
`sh` de Minix pierde ahora las variables no exportadas después de `;` o `&&`
(parece que ejecuta cada parte en un shell nuevo), así que
`TERM=minix85; export TERM` no cambia `TERM`.

## Mover ficheros entre Minix y QDOS: qdos

`qdos` copia ficheros entre Minix y cualquier sistema de ficheros QDOS (flp,
win, ram..., con los mismos nombres que usa QDOS: `flp1_fichero`,
`win1_dir_fichero`). Pasa por el propio QDOS, así que no necesita acceso a
sectores y funciona con cualquier dispositivo que QDOS sepa leer.

```
qdos -dl [NOMBRE]    lista un directorio QDOS (por defecto flp1_); l = largo, R = recursivo
qdos -r NOMBRE       copia el fichero QDOS NOMBRE a la salida estándar
qdos -w NOMBRE       copia la entrada estándar al fichero QDOS NOMBRE (lo reemplaza)
```

Ejemplo: `qdos -r flp1_notes_txt >/tmp/notes`, `qdos -w win1_copy </bin/ls`.
Si haces enlaces (`ln /bin/qdos /bin/qdosdir`, `qdosread`, `qdoswrite`) el
programa actúa como esa función, igual que `tosdir`/`tosread`/`toswrite` en el
ST; las imágenes no los incluyen. No hay conversión: el texto QDOS usa el
mismo NL que Minix.

## Reloj

Minix lee el reloj del QL al arrancar, así que `date` empieza con la fecha de
QDOS (el reloj del QL no tiene zona horaria; Minix lo muestra tal cual).
`date MMDDAAhhmm` fija solo el reloj de Minix. Para sincronizar ambos:

```
qlrtc                muestra el reloj del QL y el de Minix
qlrtc -s             fija el reloj de Minix desde el del QL
qlrtc -w             escribe el reloj de Minix en el del QL (MT.SCLCK)
```

`MT.SCLCK` solo cambia el reloj de QDOS: en un Minerva MK I (hardware) o en una
Gold Card no se conserva tras un reinicio (ver `ql/doc/TODO.md`).

## Puertos serie

`/dev/tty1` = `ser1` de QDOS, `/dev/tty2` = `ser2`. `stty` cambia la velocidad, la
paridad y el handshake en cualquier momento, y el ajuste se conserva hasta el
siguiente `stty` o el reinicio:

```
stty 9600 cts </dev/tty1      # enviar solo cuando el otro extremo lo permite (ser1h)
stty -cts </dev/tty1          # ignorar la línea de handshake (ser1i, por defecto)
```

Un QL tiene una sola velocidad para las dos líneas; con un **Hermes** en lugar del
8049 el kernel da a cada línea la suya (para enviar a dos velocidades a la vez hace
falta además Minerva). `kermit` y ZMODEM (`rz`/`sz`) funcionan sobre ellas.

**Impresora**: `/dev/lp` es `ser1`, así que `lpr FICHERO` imprime por ahí. Antes hay que
configurar la línea, por ejemplo en `/etc/rc`: `stty 9600 cts </dev/lp`. Para una
impresora en `ser2`: `rm /dev/lp; ln /dev/tty2 /dev/lp`. En un sistema instalado antes
de este cambio hay que sustituir el `/dev/lp` antiguo (`rm /dev/lp; ln /dev/tty1 /dev/lp`).

Las señales de los conectores, los límites y la evaluación del acceso directo con un
Hermes están en [ql/doc/SERIAL.md](ql/doc/SERIAL.md).

## Qué hay en `/usr` (imagen WIN)

`/usr/bin` todos los demás comandos (`make`, `ar`, `m4`, `patch`, `nroff`,
`indent`, `bawk`, `ic`, `mined`, `elvis`/`vi`, `kermit`, `rz`, `sz`, `cal`,
`mref`, `whatsnew`, `spell`, `whereis`...), `/usr/lib/dictionary` (para
`spell`), `/usr/man/man1` (se lee con `man NOMBRE`; `man intro` es una guía
rápida), `/usr/tmp` (lo usa `elvis`), `/usr/adm`. `/etc/termcap` describe la
consola de 64x32 (`TERM=minix`). `mdb` no está portado (`de` sí):
[ql/doc/DE_MDB.md](ql/doc/DE_MDB.md).

## Herramientas de imagen

| Herramienta | Para qué sirve |
|---|---|
| `ql/mkroot.sh [BLOQUES [salida]]` | construye un FS Minix raíz desde `ql/rootfs` (`nodes.txt` lista los nodos de dispositivo) |
| `ql/tools/mkminixfs.py` | crea un sistema de ficheros Minix V1 desde un directorio (máx. 64 MiB) |
| `ql/mkdisk.sh` | imagen de disquete QDOS de 720 KB `build/minix_720.img` (raíz de `FLOPPYBLOCKS` bloques, comandos en `FLOPPYCMDS`, ver `rootcmds.sh`) |
| `ql/mkwin T R U` | QXL.WIN de T MiB con raíz R y `/usr` U (necesita R+U+1 <= T) |
| `ql/mkusr.sh DEST` | construye el contenido de `/usr` (lo usa `mkwin`): comandos, diccionario, páginas de manual |
| `ql/mkman.py DEST` | empaqueta `ql/doc/man/*.txt` en el archivo que lee `man` |
| `ql/tools/type.py`, `ql/tools/runcmds.py` | teclean texto en el emulador e imprimen la consola (pruebas; `runcmds.py` también puede conectar `ser1` a un pty del anfitrión) |
| `ql/tools/mcc` | el compilador de todos los `build*.sh`: GCC con las opciones que Minix necesita; falla si hay errores de punteros de `-mshort` |
| `ql/test/regress.py [-r RAMTOP] [prueba...]` | pruebas de regresión de los comandos en un sQLux privado |
| `ql/tools/chk65536.sh fichero.c` | busca errores de compilación de punteros de GCC `-mshort` en un fuente |

Las imágenes de disco usan la extensión `.img`.

Más: [ql/doc/DEVEL.md](ql/doc/DEVEL.md) (hallazgos, decisiones, estado) y
[ql/doc/TODO.md](ql/doc/TODO.md) (pendiente).
