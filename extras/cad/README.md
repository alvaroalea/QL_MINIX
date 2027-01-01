# CAD para Sinclair QL: dibujo 2D al estilo de AutoCAD Release 10

[![English](https://img.shields.io/badge/Language-English-blue)](README.en.md)
[![Español](https://img.shields.io/badge/Language-Español-red)](README.md)

Programa de dibujo para el **Sinclair QL**, en C con las partes críticas en ensamblador. El mismo
programa funciona en tres sistemas:

- **QDOS**: `CAD_exe`.
- **CP/M-68K**, con [QL_CPM68K](https://github.com/alvaroalea/QL_CPM68K): `CAD.68K`.
- **Minix**, en una ventana de MGR, con [QL_MINIX](https://github.com/alvaroalea/QL_MINIX): `cad`.

En QDOS y CP/M hace falta un QL con 640K de RAM o más. En Minix, de momento, se prueba con 1920K.

Los comandos, sus preguntas y sus opciones son los de AutoCAD 10, en inglés. No es código de Autodesk
ni tiene relación con esa empresa.

> **Estado:** funciona en emulador; **no probado en un QL real**. Lo pendiente está en [`TODO.md`](TODO.md).

## Capturas

<table>
<tr>
<td align="center"><img src="docs/img/columbia.png" width="384" alt="COLUMBIA, el orbitador visto desde arriba"><br><sub>COLUMBIA</sub></td>
<td align="center"><img src="docs/img/ql-zoom.png" width="384" alt="QL, las teclas y el logo de Sinclair en la vista isométrica"><br><sub>QL, zoom de la isométrica</sub></td>
</tr>
<tr>
<td align="center" colspan="2"><img src="docs/img/house.png" width="384" alt="HOUSE, la planta de una casa"><br><sub>HOUSE</sub></td>
</tr>
</table>

## Arrancar en QDOS

Con el disco `acad-qdos.img` en `FLP1_`, `BOOT` arranca el programa. Vale con las ROM JS y Minerva.
No hace falta Toolkit II, pero si está se usan `DATA_USE` y `PROG_USE`, y se puede poner
`EW flp1_CAD_exe;"house"`.

| En el disco | |
|---|---|
| `BOOT` | carga el residente, elige el ratón y arranca el CAD |
| `GSX_rext` | GSX y ratón, residentes. También con `LRESPR` |
| `CAD_exe` | el programa |
| `5x8_fnt`, `SIMPLEX_shx`, `COMPLEX_shx`, `ACAD_pat` | letras y tramas |
| `*_dxf`, `*_scr` | dibujos, los scripts que los hacen y las hojas ISO |

El ratón no se puede detectar: se elige en la línea 150 de `BOOT` con `MOUSE_QIMSI`, `MOUSE_QIMI`,
`MOUSE_THOR`, `MOUSE_ICE` o `MOUSE_OFF`. Los ficheros se llaman `flp1_nombre_dxf`. Para cancelar se usa
ESC: QDOS se queda con CTRL+C.

`BOOT` sale tal cual de [`qdos/BOOT`](qdos/BOOT): se edita ahí y se repite `make qdos`, o en el propio
disco desde SuperBASIC. Escribe lo que va cargando, para ver dónde se para si algo falla.

El nombre de un dibujo se puede pasar con Toolkit II, y con Minerva aunque no esté. Sin él, la ROM JS lo ignora.

## Arrancar en CP/M-68K

    B:
    CAD              menú principal
    CAD COLUMBIA     abre COLUMBIA.DXF o, si no existe, COLUMBIA.DWG

Hace falta arrancar con el `build/cpm68k_boot.img` actual de QL_CPM68K: con un
BIOS anterior a los controladores de ratón cargables sale *CAD needs a newer BIOS*. No funciona
dentro de GEM.

Necesita 640K de RAM (una TPA de 440K). Con eso quedan 79K para el dibujo, menos que en QDOS: `QL.DXF` no cabe, y
pide 768K. Para ahorrar, no se guarda una copia de la pantalla, y al volver del texto (F1) se redibuja.

Si al arrancar hay otro ratón que no sea el QIMI, se copia su
controlador una vez: `PIP B:MOUSE.SYS=B:SER1MICR.MOU` (también `QIMSI`, `SER2MICR`,
`SER1MSYS`, `SER2MSYS`).

## Arrancar en Minix

Dentro de una ventana de MGR:

    cad              menú principal
    cad columbia     abre columbia.dxf o, si no existe, columbia.dwg

- **Ventana**: el CAD ocupa la que tenga, y se adapta cuando se cambia de tamaño o se vuelve a ver. El centro del
  dibujo se conserva. Con menos de 200x80 puntos no se ve entero.
- **Ratón**: el botón izquierdo es de MGR (menús y ventanas). En el CAD, el **derecho** marca un punto y **los dos a la
  vez** son ENTER.
- **Teclado**: el núcleo de Minix no da F1 a F5. Se usan `^T` (texto/dibujo), `^D` (coordenadas), `^G` (rejilla), `^O` (orto)
  y `^B` (snap). Un cursor que se deja pulsado va más deprisa, sin SHIFT.
- **Colores**: solo dos. Las capas se distinguen por el tipo de línea; el número de color se conserva.
- **Ficheros**: con minúsculas. Los que no están en el directorio actual se buscan en `/usr/lib/cad`, donde están las
  letras, las tramas, los dibujos y las hojas ISO.
- **Memoria**: el programa ocupa 326K, y otros 384K son para la pila y el dibujo. Es fijo: se cambia al
  compilar, con `CADHEAP`.

## Los dibujos del disco

`COLUMBIA`, `PLATE`, `HOUSE` y `QL`, que en CP/M va en otro disco, `cadql.img`. Los `.SCR` son los comandos que los hacen (`SCRIPT`). En QDOS los nombres
llevan `_` en lugar del punto. En CP/M, `MOUSE.SYS` y `*.MOU` son los controladores de ratón. En los
dos discos, `SIMPLEX` y `COMPLEX` son las letras vectoriales: palo seco y con remates.

`COLUMBIA.DXF` es el orbitador visto desde arriba, con la cabina a la derecha: un homenaje al
dibujo de las primeras versiones de AutoCAD. **No es una copia ni un calco** de aquel: está
dibujado desde cero para este disco, con las medidas públicas del orbitador (largo 122,17 pies,
envergadura 78,06, bodega de 60) y los detalles a ojo. Se distribuye con la licencia del proyecto.

## Hojas ISO

Seis scripts ponen una hoja normalizada en un dibujo nuevo, toda en la capa `SHEET`:

| | Apaisada | Vertical |
|---|---|---|
| A4 | `ISOA4L` | `ISOA4P` |
| A3 | `ISOA3L` | `ISOA3P` |
| A2 | `ISOA2L` | `ISOA2P` |

Se usan con `SCRIPT ISOA3L`. Llevan el borde de la hoja, el recuadro, las marcas de corte y de centrado y las
coordenadas de zona según ISO 5457, y un cajetín de 180 mm como el de ISO 7200. El cajetín es el
bloque `TITLE` y sus datos son atributos: el script acaba preguntándolos (ENTER deja el valor que propone).
Después se cambian con `ATTEDIT Y TITLE * *` y señalando el cajetín.

- Están en milímetros de papel, a 1:1. Para un dibujo a 1:2, después del script:
  `SCALE W 0,0 594,420  0,0 2` (con el tamaño de la hoja) y `SETVAR DIMSCALE 2`, y se plotea con la escala `1=2`.
- Dejan las cotas preparadas como en ISO 129: texto de 3,5 mm sobre la línea y a lo largo de ella, hasta 2
  decimales y sin ceros al final.
- Los scripts los escribe `tools/mksheets.py`.

`QL.DXF` es un ejemplo en A2, a 1:2: el Sinclair QL en alzado, planta, perfil e isométrica, todo en 2D. Las
medidas totales (472 x 138 x 46 mm) son las publicadas; los detalles están sacados a ojo de fotografías. Lo
escribe `tools/mkql.py`. Con `SCRIPT QL` se ve cómo se dibuja, pero en un QL normal tarda unos 12 minutos.

- Las teclas son bloques con la letra como atributo (`LEGEND`): una tecla, `COPY` múltiple, y `ATTEDIT` pone
  la letra a cada una. El hueco de los Microdrives y el logo de Sinclair también son bloques.
- El logo son líneas, a partir de [Sinclair.svg](https://commons.wikimedia.org/wiki/File:Sinclair.svg) de
  Wikimedia Commons (dominio público). Es una marca de sus dueños.
- Ocupa 87K de los 116K que hay para dibujar en un QL con 640K, en QDOS. Lo demás es para la lista de pantalla.

![El Sinclair QL en una hoja A2](docs/img/ql.png)

## Uso

- La letra 5x8 es `5X8.FNT`, un tipo de letra de GEM que el CAD carga en GSX (función 119) y quita
  al salir. Si falta el fichero, o GSX no sabe cargarlo, usa la letra de la consola: caben
  menos columnas y la zona de dibujo y el menú se ajustan (los menús largos acaban en `more...`).
  El menú principal siempre va con la letra de la consola.
- Abajo, dos líneas de comandos con letra de 5x8; a la derecha, el menú de pantalla; arriba,
  la capa, los modos y las coordenadas.
- Ratón: botón izquierdo, punto; derecho, ENTER. Sin ratón, los cursores mueven la cruz (con
  SHIFT, más deprisa) y ENTER marca.
- Puntos: `x,y`, `@dx,dy`, `@dist<ángulo`, `@`. Modos de referencia: `END MID CEN NOD QUA INT
  INS PER TAN NEA` y `NON` (ninguno), y `OSNAP` para dejarlos puestos.
- El espacio es ENTER, y ENTER solo repite el último comando. ESC cancela (y en CP/M también `^C`).
- F1 texto/dibujo, F2 coordenadas, F3 rejilla, F4 orto, F5 snap.
- `'ZOOM`, `'PAN`, `'REDRAW`, `'VIEW`, `'SETVAR` y `'HELP` valen dentro de otro comando.

**Dibujo:** POINT LINE CIRCLE ARC PLINE DONUT POLYGON ELLIPSE SOLID TRACE TEXT DTEXT HATCH
BASE BLOCK WBLOCK INSERT MINSERT ATTDEF DIM DIM1.
**Edición:** ERASE OOPS MOVE COPY ROTATE SCALE MIRROR STRETCH ARRAY OFFSET FILLET CHAMFER TRIM
EXTEND BREAK EXPLODE CHANGE CHPROP PEDIT DIVIDE MEASURE ATTEDIT U UNDO REDO.
**Vista:** ZOOM PAN REDRAW REGEN VIEW VPOINT PLAN FILL QTEXT ATTDISP.
**Ajustes:** LAYER COLOR LINETYPE LTSCALE STYLE LIMITS UNITS SNAP GRID ORTHO OSNAP APERTURE BLIPMODE SETVAR.
**Impresión:** PLOT.
**Consulta y ficheros:** LIST DBLIST DIST ID AREA STATUS HELP SAVE END QUIT NEW DXFIN DXFOUT
SCRIPT DELAY FILES ATTEXT.

## Bloques en ficheros

Cada pieza es un DXF normal, que también se puede abrir como dibujo.

| | |
|---|---|
| `WBLOCK pieza` y ENTER en el nombre del bloque | pide el punto base y los objetos, los graba y los borra (`OOPS` los recupera) |
| `WBLOCK pieza BLOQUE` | graba un bloque del dibujo; con `=`, el que se llama como el fichero |
| `WBLOCK otro *` | graba todo el dibujo sin las capas, bloques y estilos que no usa |
| `INSERT pieza` | si no hay un bloque con ese nombre, lo busca en `pieza.DXF` |
| `INSERT bloque=fichero`, `INSERT pieza=` | lee el fichero aunque el bloque ya exista, y lo cambia en todo el dibujo |
| `BASE` | punto por el que se cogerá este dibujo al insertarlo en otro (`$INSBASE`) |

Las capas, los estilos y los bloques de dentro que ya existan en el dibujo se quedan como están. Un DWG
hay que abrirlo antes y grabarlo como DXF. `U` quita lo insertado, pero no deshace el cambio de un bloque.

## Atributos

Son textos que el bloque pide al insertarlo.

1. `ATTDEF` define cada uno: modos (I invisible, C constante, V verificar, P predefinido), etiqueta, pregunta,
   valor por defecto y sitio, como en `TEXT`.
2. `BLOCK` lo mete en el bloque con el resto de los objetos. Se preguntan en el orden en que se han elegido.
3. `INSERT` pregunta los valores. Con `SETVAR ATTREQ 0` no pregunta y pone los de por defecto.

- `ATTEDIT` cambia valor, posición, altura, ángulo, estilo, capa o color, uno a uno; o, contestando `N` a la
  primera pregunta, un trozo de texto en todos los que coincidan. Se señalan los bloques, no los atributos.
- `ATTDISP`: ver todos (`ON`), ninguno (`OFF`) o según el modo de cada uno (`Normal`).
- `ATTEXT` saca una lista a un fichero `.TXT`, separada por comas (`C`) o en columnas (`S`). La plantilla es otro
  `.TXT` con un campo por línea, como `BL:NAME C012000` (12 letras) o `PRICE N008002` (número de 8 con 2
  decimales). También valen `BL:X BL:Y BL:Z BL:NUMBER BL:LAYER BL:ORIENT BL:XSCALE BL:YSCALE BL:ZSCALE`,
  y `BL:LEVEL`, que siempre es 1.
  Sin plantilla salen el nombre, la posición y todos los atributos, con una primera línea de títulos.
  Los bloques que están dentro de otro no salen.

## Cotas

`DIM` se queda en `Dim:` hasta `EXIT`; `DIM1` hace una sola. Bastan tres letras de cada orden:

| | |
|---|---|
| `HOR` `VER` `ALI` `ROT` | horizontal, vertical, alineada, girada |
| `BAS` `CON` | otra desde el mismo origen que la última, o a continuación de ella; con ENTER se elige de cuál |
| `RAD` `DIA` `ANG` | radio, diámetro, ángulo entre dos líneas |
| `LEA` `CEN` | flecha con texto, marca de centro |
| `HOM` `NEW` `UPD` | devolver el texto a su sitio, cambiarlo, rehacer la cota con las variables de ahora |
| `STA` `STY` `RED` `UND` `EXIT` | ver las variables, elegir la letra, redibujar, deshacer, salir |

![Tipos de cota](docs/img/dims.png)

- **Son asociativas:** cada una es un objeto que guarda los puntos que mide. Con `STRETCH`, `SCALE`, `ROTATE` o
  `MIRROR` se vuelve a medir y a dibujar. Hay que incluirla en la selección, como en AutoCAD.
- Si en la ventana de `STRETCH` solo entra el texto, se mueve el texto.
- En el texto, ENTER deja la medida y `<>` la mete en otro: `<> typ`. Si se escribe un número, ya no cambia.
- `EXPLODE` la separa en líneas, flechas y texto. Con `DIMASO` en 0 ya nacen sueltas.
- Las variables `DIM...` son las de AutoCAD 10: se cambian en `Dim:` o con `SETVAR`, y se guardan en el dibujo.
  La más útil es `DIMSCALE`, que agranda texto y flechas. Las de texto se borran con un punto.
- Tolerancias con `DIMTOL` o `DIMLIM`, `DIMTP` y `DIMTM`; otras unidades con `DIMALT`; rayas en vez de flechas con
  `DIMTSZ`; flechas propias con un bloque en `DIMBLK`.
- Al rehacer una cota se usan las variables de ese momento, también en las que vienen de otro programa.

## Tramas

`HATCH` pregunta el patrón, la escala, el ángulo y los objetos del contorno, como AutoCAD 10.

- **Patrones**: los de `ACAD.PAT` (`ACAD_pat` en QDOS), un fichero de texto con el formato de AutoCAD. El del disco está
  hecho aquí, con los más usados (`ANSI31` a `ANSI38`, `BRICK`, `DOTS`, `NET`, `HONEY`...). Se puede cambiar por otro.
  `?` los lista.
- **Escala**: los patrones están en pulgadas. En un dibujo en milímetros, 25.4.
- **`U`**: líneas a la distancia y con el ángulo que se digan, sencillas o cruzadas.
- **`SOLID`**: relleno entero. Es el único que pinta GSX, porque es mucho más rápido.
- **Huecos**: un contorno dentro de otro es un hueco, y otro dentro de él se vuelve a rellenar. Con `,O` detrás del
  nombre solo se rellena lo de fuera, y con `,I` no se respetan los huecos.
- **Textos**: si se eligen también, la trama no los pisa.
- **`*` delante del nombre**: deja líneas sueltas. `EXPLODE` hace lo mismo después.
- **En el DXF** van como un bloque `*X` con las líneas, como en AutoCAD 10, para que las vea cualquier programa. Unos
  comentarios permiten leerlas aquí otra vez como tramas. Los dibujos con las tramas de GSX de antes se abren con
  líneas parecidas.

## PLOT

Dibuja en un plotter **HPGL**, por `LST:` o en un fichero `.PLT`. Pregunta lo mismo que
AutoCAD 10: qué parte (Display, Extents, Limits, View, Window), fichero o no, unidades, origen,
tamaño, giro, ancho de pluma, número de plumas y escala (`1=50`, o `F` para que quepa). Las
respuestas valen para el siguiente PLOT, hasta salir del programa.

- En QDOS el plotter va por SER2 (sin probar), y los ficheros acaban en `_plt`. Lo que sigue sobre
  `LST:` es de CP/M. En Minix va por `/dev/lp` (sin probar) y los ficheros acaban en `.plt`.
- `LST:` es SER2 a 9600 baudios. Se cambia con `SERCFG` antes de arrancar el CAD. Si el
  plotter para la transmisión se le espera; `^C` cancela y levanta la pluma.
- **Con el ratón serie en SER2** hay que plotear a fichero, o pasar `LST:` a SER1. Además, con un
  8049 (sin Hermes) un ratón serie en cualquier puerto deja la salida a 1200 baudios.
- Un fichero se manda después con `PIP LST:=PLATE.PLT`, o se abre en un PC con un visor de HPGL.
- El color 1 va con la pluma 1, el 2 con la 2, etc. Con una sola pluma, todo va con ella.
- Los tamaños (A4, A3, A y B) son aproximados a lo que alcanza un plotter de sobremesa. Se puede
  dar otro, hasta 800 mm. El origen es la esquina inferior izquierda del plotter; los grandes lo
  tienen en el centro.
- Las áreas se rellenan con líneas separadas el ancho de la pluma. Las tramas son las mismas líneas
  del dibujo. Solo usa IN, SP, PU, PD y LT.

## Formatos

- **DXF** ASCII: lee y escribe. Escribe como AutoCAD 10 (AC1006), y lee también los de versiones posteriores si
  conoce sus entidades.
- **DWG** de Release 10 (AC1006): **solo lee**; SAVE lo graba como DXF. Los DWG de otras versiones
  se rechazan con un aviso.
- Las cotas van como `DIMENSION`, con su dibujo en un bloque `*D`, como en AutoCAD.
- Lo que no se entiende se cuenta y se avisa al cargar. En un DWG, también las definiciones de atributos.

El formato DWG no está publicado. Con un dibujo real de Release 10, que no se incluye, solo se
han podido comprobar las tablas, los bloques, INSERT, las líneas y las caras 3D. LINE, ARC,
CIRCLE, TEXT, POLYLINE y las demás entidades 2D están probadas solo con un DWG fabricado aquí
(`test/mkdwg.py`), no con uno de AutoCAD. Cada registro lleva su tamaño, y el que no cuadra
se salta.

## Diferencias con otros CAD

- Solo dibuja y edita en 2D. El 3D de un fichero se conserva y se puede **ver** con VPOINT, sin
  ocultar líneas.
- En `DIM` faltan los comandos posteriores a la versión 10 (ORDINATE, TEDIT, OBLIQUE, estilos de cota). DIMSHO se
  guarda, pero no hace nada.
- Una trama guarda su contorno, no sus líneas: ocupa poco, y al estirar la pieza se adapta.
- Los tipos de línea son los de GSX: sus trazos no cambian con la escala. `LTSCALE` solo lo recuerda.
- WBLOCK e INSERT de un fichero usan DXF, no DWG.
- ATTEXT no tiene la opción DXF, y no hay DDATTE.
- La memoria libre es para el dibujo, y con más memoria suben también los límites. `STATUS` dice los de cada máquina.
  Con un dibujo nuevo, en QDOS, según la RAM total:

  | | 640K | 3968K | 15232K |
  |---|---|---|---|
  | Libre para el dibujo | 116K | 3,3 MB | 14,2 MB |
  | Bloques / capas / estilos | 120 / 64 / 8 | 662 / 250 / 64 | 2555 / 250 / 64 |
  | Objetos seleccionados | 1400 | 7915 | 30000 |
  | Segmentos en `TRIM`, `HATCH` o `AREA` | 400 | 1123 | 3647 |
  | Puntos en el contorno de una trama | 370 | 670 | 1720 |

  En lo libre entra la lista de lo que hay en pantalla. Si el dibujo necesita ese sitio lo ocupa, y entonces redibujar
  es más lento.
- Con poca memoria, lo borrado se tira entre orden y orden, y `U` solo deshace lo último. Avisa la primera vez.
- No hay SHAPE, PRPLOT, SKETCH, PURGE, RENAME, TIME, SELECT, MULTIPLE, ISOPLANE, AutoLISP, ni Spline en PEDIT.
- La pantalla tiene 4 colores: los demás se dibujan con el más parecido. El número se conserva.

## Compilar

Hace falta [QL_CPM68K](https://github.com/alvaroalea/QL_CPM68K), también para QDOS: de ahí salen las
herramientas, `libgem`, GSX, los controladores de ratón y el emulador de las pruebas. Además, lo que él
necesita: `qcc` (xtc68) y `vasmm68k_mot`. Se busca al lado de este proyecto, en `../QL_CPM68K`;
si está en otro sitio, se dice con la variable `CPM68K`.

    make qdos                   # build/qdos/acad-qdos.img, disco de 720K que arranca con BOOT
    make                        # build/cad.img, disco de CP/M para B:, y cadql.img, con el dibujo del QL
    make test-qdos              # pruebas de QDOS, en sQLux (../sQLux-mcp o SQLUX_DIR)
    make test                   # pruebas de CP/M, en qlemu (compila antes QL_CPM68K)
    make minix                  # build/minix/usr, lo que va en /usr de Minix
    make test-minix             # pruebas de Minix, en sQLux
    make CPM68K=~/otro/sitio

`make test` necesita una ROM Minerva, en la variable `QLROM`.

Para Minix no hace falta QL_CPM68K, pero sí [QL_MINIX](https://github.com/alvaroalea/QL_MINIX) ya compilado, en
`../QL_MINIX` o en la variable `MINIX`, con su GCC. Su `ql/build_cad.sh` mete el CAD en la imagen. Las pruebas usan una
copia de esa imagen (`ql/build/minix.win`, o la variable `WIN`).

QL_CPM68K lleva una copia de este proyecto en `extras/cad` (`git subtree`). Allí se compila con
`make cad`, que deja el disco en `build/cad/cad.img`. Los cambios se hacen aquí.

## Velocidad (CP/M, en el emulador)

Cargar `CAD.68K` lleva unos 30 segundos.

| | Abrir (leer y dibujar) | `REGEN` |
|---|---|---|
| `COLUMBIA`, 140 entidades | 12 s | 3 s |
| `QL`, 714 entidades | 111 s (27 de lectura) | 84 s |

## Fuentes

- `src/cpm.c` y `src/cpm.s`, `src/qdos.c` y `src/qdos.s`, o `src/minix.c` y `src/minixrt.s`: todo lo que depende del sistema (arranque,
  memoria, teclado, nombres, ficheros y plotter). La interfaz está en `src/cad.h`. Se elige al compilar.
- `gsxq/`: `GSX_rext`. Usa sin cambios `src/gsx.s`, el GSX del BIOS de QL_CPM68K, y las rutinas de
  ratón de QL_GEM y de QL_CPM68K. No tiene nada del CAD: otro programa puede usarlo como dice `gsxq/qdos.inc`.
  No están las funciones de entrada de GSX (28 a 31).
- `src/minix.c` hace además de GSX: convierte sus funciones en órdenes de MGR. Es lo único que se compila con GCC, lo demás
  va con c68, como en los otros dos sistemas. `src/minixrt.s` une los dos.
- `src/view.c`: la vista y todo lo que va a la pantalla, siempre con GSX.
- `src/cadasm.s`: transformación de puntos y recorte.
  `src/cadfp.s`: coma flotante IEEE de doble precisión. `fonts/font5x8.inc` es la letra 5x8 de
  X Window (dominio público), con tres signos cambiados.
- `src/*.c`: `cmds` (comandos y menú), `ui` (diálogo), `view` (vista), `db` (dibujo y deshacer),
  `geom`, `draw`, `edit`, `attr`, `hatch`, `dim`, `dxf`, `dwg`, `plot`, `util`.
- Letras: *The Hershey Fonts were originally created by Dr. A. V. Hershey while working at the
  U. S. National Bureau of Standards*, en el formato JHF de
  [hershey-fonts](https://github.com/kamalmostafa/hershey-fonts). `tools/mkshx.py` las pasa a SHX.

## Licencia

**GNU GPL v2 o posterior** (ver [`LICENSE`](LICENSE)), salvo `gsxq/gsxrext.s` y el `GSX_rext` que sale de
él, que son **GPL v3**. Las letras conservan la suya (arriba).
