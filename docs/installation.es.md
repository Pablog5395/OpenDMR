# Guía de instalación de OpenDMR

Sustituye el firmware original del **Baofeng DM-32 / DM-32UV** por OpenDMR, actualízalo más adelante y vuelve al firmware original. Español: [installation.es.md](installation.es.md) · English: [installation.en.md](installation.en.md) · 中文：[installation.md](installation.md).
Para usarlo una vez instalado, consulta el [manual de usuario](manual.es.md).

> ⚠️ **Flashear conlleva riesgo de dejar el radio inutilizado; lo haces bajo tu propia responsabilidad.**
> **El primer paso debe ser la copia de seguridad**: la memoria flash de datos contiene **los datos de calibración de transmisión y recepción propios de este radio**, que no se pueden recuperar de otro equipo.
> Con la copia de seguridad hecha, todo se puede restaurar por completo incluso si la escritura falla: el chip tiene un bootloader grabado en ROM, así que una memoria flash de programa dañada siempre se puede volver a escribir.

## Contenido

1. [Preparación](#1-preparación)
2. [Copia de seguridad (obligatoria)](#2-copia-de-seguridad-obligatoria)
3. [Escritura del firmware](#3-escritura-del-firmware)
4. [Primer arranque](#4-primer-arranque)
5. [Escritura del codeplug](#5-escritura-del-codeplug)
6. [Actualización](#6-actualización)
7. [Volver al firmware original](#7-volver-al-firmware-original)
8. [Preguntas frecuentes](#8-preguntas-frecuentes)

---

## 1. Preparación

### El paquete de lanzamiento

Descarga **`OpenDMR-<versión>.zip`** de la página de versiones (Releases) y descomprímelo en una carpeta (todos los comandos siguientes se ejecutan en esa carpeta). Contiene:

| Archivo | Para qué sirve |
|---|---|
| `opendmr.bin` | El firmware |
| `opendmr_BFUV32.bin` | El mismo firmware, con la cabecera del modo de actualización original (solo para casos especiales como [7](#7-volver-al-firmware-original)) |
| `tools/backup/dm32_dump.py`, `tools/backup/dumper/dumper.bin` | Herramienta de copia de seguridad / escritura (a través del bootloader del chip) |
| `tools/fonts/ttf/RobotoCondensed-VF.ttf` | La fuente que usa esa herramienta para mostrar texto en la pantalla del radio |
| `tools/debug/fw_update.py`, `tools/debug/updater/updater.bin` | Para las actualizaciones habituales (mientras el radio ejecuta OpenDMR) |
| `tools/debug/pin_wipe.py` | Borra un PIN de encendido / bloqueo olvidado (radio apagado, ejecuta y enciéndelo en 30 s; se conservan el codeplug y los ajustes) |
| `tools/ids/id_db.py` | Genera y escribe la base de datos de IDs de DMR con ubicaciones (manual de usuario, sección 13) |
| `tools/common/cable_speed.py` | Ajuste de velocidad del cable de programación (`--baud`) compartido por las herramientas anteriores |
| `docs/manual.md`, `docs/manual.en.md`, `docs/manual.es.md`, `docs/manual/` | Manual de usuario |
| `opendmr-cps.html` | Nuestro software de programación (OpenDMR CPS): abre con doble clic en Chrome / Edge; consulta [5](#5-escritura-del-codeplug) |
| `docs/installation.md`, `docs/installation.en.md`, `README.md`, `README.en.md`, `README.es.md` | Esta guía y la descripción del proyecto |
| `licences/` | Licencias OFL de las fuentes (Roboto Condensed, Noto Sans SC) |
| `VERSION.txt` | Versión, commit de git y fecha de empaquetado |

Otro archivo adjunto, **`SHA256SUMS.txt`**, contiene los valores de verificación; puedes comprobarlos con `certutil -hashfile OpenDMR-<versión>.zip SHA256`.

Para el codeplug puedes usar el **OpenDMR CPS** incluido en el paquete (`opendmr-cps.html`, también disponible por separado en la página de versiones) o el **OpenGD77 CPS**
(que no está en el paquete: descárgalo tú mismo de <https://www.opengd77.com/>, en una versión compatible con DM32/UV008; probada con E2026.07.13.01). Consulta
[5](#5-escritura-del-codeplug).

### Ordenador

- Windows 10 / 11.
- **Python 3** (<https://www.python.org/downloads/>; marca «Add python.exe to PATH» durante la instalación) y, a continuación, en PowerShell:

  ```powershell
  py -m pip install pyserial pillow
  ```

  (pillow es opcional; con él instalado, la pantalla del radio muestra también texto explicativo.)

### Cable de programación

- Sirve el cable CH340 original del radio; un cable con chip FTDI (por ejemplo, BTECH PC03) es más fiable.
- Al conectarlo, comprueba en «Administrador de dispositivos → Puertos (COM y LPT)» qué puerto COM le corresponde (los comandos siguientes usan `COM6`: cámbialo por el tuyo). Si el CH340 no tiene controlador, instálalo.
- Introduce el conector hasta el fondo: la toma de programación del DM-32 es muy ajustada y, si no entra por completo, la comunicación falla.

### Batería

Cárgala por completo antes de empezar. Todo el proceso (principalmente la copia de seguridad) tarda unos 40 minutos.

---

## 2. Copia de seguridad (obligatoria)

El DM-32 tiene dos chips de memoria flash:

| Chip | Contenido | Tiempo de copia |
|---|---|---|
| Memoria flash de programa (25Q08 o 25Q16, 1 ~ 2 MB) | Bootloader, firmware original | aprox. 1 minuto |
| Memoria flash de datos (25Q128, 16 MB) | Codeplug original, fuentes, voz, **calibración** | aprox. 13 minutos |

**Lee cada chip dos veces**; solo dos lecturas idénticas constituyen una copia de seguridad fiable.

Cada ejecución sigue los mismos pasos:

1. **Apaga el radio** y conecta el cable de programación;
2. Ejecuta el comando; aparece `switch the radio on now (within 30 s)`;
3. **Enciende el radio en un plazo de 30 s, sin pulsar ninguna tecla.** Es normal que la pantalla esté en negro o muestre el progreso y que el indicador luminoso esté apagado;
4. Espera a que termine el comando (muestra los bytes y los segundos) y **apaga el radio** antes de continuar con el siguiente.

```powershell
mkdir backup
py -u tools\backup\dm32_dump.py COM6 program backup\program-1.bin
py -u tools\backup\dm32_dump.py COM6 program backup\program-2.bin
py -u tools\backup\dm32_dump.py COM6 data    backup\data-1.bin
py -u tools\backup\dm32_dump.py COM6 data    backup\data-2.bin
```

Comprueba si las dos lecturas son iguales:

```powershell
fc.exe /b backup\program-1.bin backup\program-2.bin
fc.exe /b backup\data-1.bin backup\data-2.bin
```

Ambas deben mostrar **«No se encontraron diferencias»** (FC: no differences encountered). Si no es así, vuelve a leer hasta obtener dos copias iguales.

Copia la carpeta `backup` a otro lugar (nube, memoria USB), guárdala bien y **anota en ella el número de serie de este radio**: la copia de seguridad de cada radio solo sirve para ese radio.

---

## 3. Escritura del firmware

Igual que para la copia de seguridad: apaga el radio, ejecuta el comando, enciéndelo en 30 s sin pulsar ninguna tecla. `--write` solo escribe los sectores de 4 KB que difieren del archivo, verifica cada uno releyéndolo y al final vuelve a compararlo todo.

```powershell
py -u tools\backup\dm32_dump.py COM6 program opendmr.bin --write --start 0xC000
```

(Por debajo de `0xC000` está el bootloader, que no se toca.) Al terminar debe aparecer `... sectors written, all ... the same as the file`. Apaga el radio.

---

## 4. Primer arranque

El radio arranca directamente en la pantalla de canal. En el primer arranque no hay ajustes, así que el firmware usa los valores por defecto; el codeplug está vacío y se escribe en el siguiente paso con el CPS.

Se recomienda hacer primero lo siguiente:

- **Idioma**: mantén pulsada la tecla de menú (la izquierda bajo la pantalla) para abrir el menú principal → Opciones → Idioma; pulsa la tecla de menú para alternar entre 中文 / English;
- **Tu ID de DMR**: Opciones → Ajustes generales → ID propio (también se puede configurar en el CPS);
- **Hora y fecha**: menú principal → Información del radio → Hora / Fecha (con fijación del GPS se ajustan automáticamente; consulta «GPS» en el manual de usuario).

Las teclas y las distintas pantallas están en el [manual de usuario](manual.es.md).

---

## 5. Escritura del codeplug

Ambos programas sirven; el formato del codeplug es el mismo, así que se pueden usar indistintamente:

| | OpenDMR CPS (`opendmr-cps.html` en el paquete) | OpenGD77 CPS |
|---|---|---|
| Instalación | No requiere instalación: abre con doble clic en Chrome / Edge | Programa para Windows |
| Nombres en chino | Se pueden introducir (se escriben en GB2312 y se muestran correctamente en el radio) | Sin probar |
| Canales P25 y NAC, AM / USB / LSB | Se pueden editar | P25 aparece como DMR, AM etc. como analógico; al editar se pierden |
| Ajustes del radio (niveles de potencia, retroiluminación, ganancia del micrófono, etc.) | Se leen y se escriben | No se leen ni se escriben |
| Base de datos de IDs de DMR (muestra el nombre de quien llama) | Aún no se puede escribir | Se puede escribir |

**OpenDMR CPS**:

1. Abre `opendmr-cps.html` con Chrome o Edge;
2. Enciende el radio **con normalidad** (ejecutando OpenDMR), conecta el cable de programación, haz clic en «Conectar al radio» y elige el puerto serie del cable;
3. «Leer del radio» → edita → «Escribir en el radio»; al terminar, el radio se reinicia automáticamente. Antes de escribir puedes usar «Guardar archivo» para hacer una copia de seguridad.

**OpenGD77 CPS**:

1. Descarga el OpenGD77 CPS de <https://www.opengd77.com/> (una versión compatible con DM32/UV008; probada con E2026.07.13.01) e instálalo;
2. Abre el OpenGD77 CPS y selecciona **Radio type DM32/UV008**;
3. Enciende el radio **con normalidad** (ejecutando OpenDMR) y conecta el cable de programación;
4. Primero haz un **Read codeplug**, edita los canales, zonas, contactos, listas de TG, etc. y después haz un **Write codeplug**.

Durante la lectura o la escritura, la pantalla del radio muestra qué parte se está leyendo o escribiendo y el progreso; no desconectes el cable.

- El CPS original y los archivos de codeplug originales **no se pueden usar**: hay que rehacer el codeplug.
- El OpenGD77 CPS también puede escribir la base de datos de IDs de DMR (muestra el nombre de quien llama) y los elementos orbitales de los satélites de aficionados; no lee ni escribe los ajustes del radio: cámbialos en el menú del radio
  o con el OpenDMR CPS.

---

### Idioma de la interfaz

El firmware solo trae inglés. Los demás idiomas (chino, español, etc.) y la fuente china `cjk.bin` los mantienen sus traductores en [opendmr-languages](https://github.com/va3bpf/opendmr-languages):
descárgalo (Code → Download ZIP) y descomprímelo. En el OpenDMR CPS, conecta el radio, abre la página «Idioma de la interfaz», haz clic en «Elegir carpeta» y selecciona su
carpeta `languages`; marca los idiomas que quieras y haz clic en «Escribir en el radio» (el chino con su fuente tarda unos 2 minutos). Después selecciónalo en «Opciones → Language» del radio.
Incluso si usas la interfaz en inglés, merece la pena escribir el chino: los caracteres chinos de los nombres de canales y contactos necesitan su fuente.

---

## 6. Actualización

Con OpenDMR en funcionamiento, para instalar una versión nueva no hace falta apagar el radio ni acertar con el momento del arranque: deja el cable conectado y el radio encendido con normalidad, y ejecuta:

```powershell
py tools\debug\fw_update.py opendmr.bin --port COM6
```

Solo se escriben los sectores modificados (unos 35 s si se reescriben todos), la pantalla del radio muestra el progreso y al terminar se reinicia. Los ajustes y el codeplug se conservan.

La velocidad del cable de programación se elige automáticamente (la más rápida que funcionó la última vez en este puerto). Si el cable es inestable, especifica una velocidad, por ejemplo `--baud 250000`; `--baud 115200` es la más lenta y la más fiable. `id_db.py write` y `tools/lang/lang_tool.py` aceptan el mismo `--baud`.

Si actualizas desde la versión 0.7.0 o anterior, los idiomas y las fuentes tienen un formato nuevo: tras la actualización la interfaz aparece en inglés y no se muestran los nombres en chino. Escríbelos una vez con el CPS siguiendo «Idioma de la interfaz» en la sección 5;
lo mismo cuando cambie un idioma en versiones posteriores: lo que el radio ya tiene igual no se vuelve a escribir.

Si `fw_update.py` falla y el radio no arranca, vuelve a escribir `opendmr.bin` con el método de la sección 3 (radio apagado y handshake al encendido).

---

## 7. Volver al firmware original

Vuelve a escribir la copia de seguridad **de este radio** (radio apagado, ejecuta el comando y enciéndelo en 30 s):

```powershell
py -u tools\backup\dm32_dump.py COM6 program backup\program-1.bin --write
py -u tools\backup\dm32_dump.py COM6 data    backup\data-1.bin --write
```

`--write` solo modifica los sectores que difieren. Tras escribir ambas memorias, el radio queda exactamente igual que cuando se hizo la copia (firmware original, codeplug, voz y calibración).

Si solo quieres volver al firmware original y conservar la memoria flash de datos: mantén pulsadas **PTT + SK1** al encender el radio para entrar en el modo de actualización original y escribe el firmware original con el Firmware loader del CPS original. Lo que OpenDMR haya escrito en la memoria flash de datos (fuente china, codeplug, ajustes) sigue ahí, y es posible que se hayan sobrescrito datos que usa el firmware original: para una restauración completa, vuelve a escribir la copia de la memoria flash de datos.

---

## 8. Preguntas frecuentes

**No ocurre nada después de `switch the radio on now` o aparece un error**

- El radio debe estar **apagado** al empezar; enciéndelo cuando aparezca el mensaje y no pulses ninguna tecla al arrancar.
- Si un radio con OpenDMR no se apaga con la perilla, **retira la batería** y vuelve a colocarla.
- Comprueba el número de puerto COM y que el conector esté introducido hasta el fondo.
- Prueba con otro cable de chip distinto (los cables CH340 son más exigentes con el momento del arranque; los cables FTDI son más estables).
- `py -u tools\backup\dm32_dump.py COM6 program --speedtest` sirve para ver la velocidad que alcanza ese cable; si es inestable, añade `--baud 115200` (más lento, pero más fiable).

**La escritura se interrumpe a mitad de proceso**

No pasa nada. Vuelve a ejecutar la misma orden: solo se escriben los sectores diferentes; los ya escritos no se repiten. El bootloader está grabado en el chip, así que una memoria flash de programa dañada siempre se puede volver a escribir.

**El chino aparece como cuadrados o en blanco**

Falta la fuente china o no se ha escrito por completo: escríbela con el CPS siguiendo «Idioma de la interfaz» en la sección 5 (la fuente china `cjk.bin` se escribe junto con el chino). Si el texto de la interfaz aparece como «??»,
la causa es la misma.

**El número de versión en la pantalla tras la actualización**

Menú principal → Información del firmware: la primera línea muestra la versión (commit de git) y la hora de compilación.

**Cuánto tiempo hay que conservar la copia de seguridad**

Para siempre. Los datos de calibración de la copia se midieron en la fábrica cuando se fabricó este radio; sin ellos, la potencia de transmisión y la sensibilidad de recepción dejan de ser exactas.
