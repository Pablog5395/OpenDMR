# OpenDMR — Firmware de código abierto para el Baofeng DM-32UV

[中文](README.zh.md) · [English](README.en.md) · **Español** · **[Guía de instalación](docs/installation.es.md)** · **[Manual de usuario](docs/manual.es.md)** · [Apoyar el proyecto](#apoyar-el-proyecto)

Firmware de código abierto para el **Baofeng DM-32 / DM-32UV** (SoC **HR_C7000** = CPU CK803S + módem DMR + códec de audio).
El código fuente está abierto: se puede usar, modificar y compartir libremente con fines no comerciales; el uso comercial requiere el permiso del autor (ver «Licencias»).

- Reescrito sobre FreeRTOS; las funciones se han trasladado del OpenDM32 de RA4FHE (Alexey) (el port del OpenGD77 al DM-32, con uC/OS-III);
- interfaz rediseñada (resolución nativa 240×320, 中文 / English / Español);
- DMR usa nuestro propio vocoder compatible con AMBE+2 (submódulo `vocoder/`), y P25 nuestro propio vocoder IMBE e interfaz de aire (submódulo `p25/`),
  **sin contener ningún código del firmware de fábrica**.

Funciones: transmisión y recepción en DMR / FM / **P25** (llamadas de grupo en simplex Phase 1) / **NXDN** (llamadas de grupo e individuales en simplex NXDN48) / **M17** / **YSF** (System Fusion DN en simplex),
canales y VFO, escaneo, doble escucha (dual watch), contactos, últimas llamadas, radio de difusión FM, GPS, balizas APRS, pasadas de satélites aficionados,
punto de acceso DMR (MMDVM), VOX, teclas personalizables… consulta el [manual de usuario](docs/manual.es.md).

<p align="center">
  <img src="docs/manual/zh/channel-idle.png" width="240" alt="Recepción DMR">
  <img src="docs/manual/zh/vfo-idle.png" width="240" alt="VFO">
  <img src="docs/manual/zh/main-menu.png" width="240" alt="Menú principal">
</p>
<p align="center">
  <img src="docs/manual/zh/last-heard.png" width="240" alt="Últimas llamadas">
  <img src="docs/manual/zh/gps.png" width="240" alt="GPS">
  <img src="docs/manual/zh/fm-radio.png" width="240" alt="Radio FM">
</p>

> ⚠️ **Flashear el firmware puede dejar el radio inutilizable; lo haces bajo tu propia responsabilidad. Antes de flashear nada, haz una copia de seguridad completa de ambos chips de memoria flash**
> (sección 2 de la [guía de instalación](docs/installation.es.md)).
> La copia contiene **los datos de calibración de transmisión y recepción exclusivos de este radio**; no se pueden recuperar de otro equipo.

---

## Instalación

Usuarios normales: descarga el paquete desde [Releases](../../releases) y sigue la [guía de instalación](docs/installation.es.md) (copia de seguridad → firmware y fuente china → escribir el codeplug con el CPS de OpenGD77).

## Estructura del repositorio

| Ruta | Contenido |
|---|---|
| `src/` | Código fuente del firmware (`make`, ver más abajo) |
| `vocoder/` | Submódulo, repositorio [va3bpf/dmr-vocoder](https://github.com/va3bpf/dmr-vocoder): nuestro vocoder DMR (compatible con AMBE+2): algoritmo, verificación en Python, C de punto fijo (`c/ambe/`, usado directamente por el firmware), pruebas y documentación |
| `p25/` | Submódulo, repositorio [va3bpf/p25-core](https://github.com/va3bpf/p25-core): vocoder IMBE e interfaz de aire de P25 Phase 1 (tramas, corrección de errores), código C y pruebas en el PC; la parte del radio está en [docs/p25.md](docs/p25.md) (en chino) |
| `ysf/` | Documentación y herramientas de prueba de YSF (System Fusion): [README.md](ysf/README.md) (en chino) describe el proceso y los resultados; [facts.md](ysf/facts.md) recoge la interfaz de aire a partir de las especificaciones públicas de Yaesu; `py/` modelado, demodulación y pruebas con radio y punto de acceso; `c/` compila en el PC la parte YSF del firmware |
| `nxdn/` | Investigación y herramientas de prueba de NXDN48 (implementado por nosotros a partir de la especificación pública NXDN TS 1-A): [README.md](nxdn/README.md) (en chino) describe el proceso y los resultados; `py/` scripts de demodulación, tramas, transmisión e interoperabilidad con puntos de acceso; `c/` compila en el PC la parte NXDN del firmware para comparar |
| `docs/` | [Guía de instalación](docs/installation.es.md), [manual de usuario](docs/manual.es.md) (capturas en `docs/manual/`); documentación para desarrolladores, también en español: [architecture.es.md](docs/architecture.es.md) (arquitectura), [ui-design.es.md](docs/ui-design.es.md) (diseño de interfaz), [coding-style.es.md](docs/coding-style.es.md), [fd6818-registers.es.md](docs/fd6818-registers.es.md) (registros del chip de RF), [i18n.es.md](docs/i18n.es.md) (diseño multilingüe; léelo si quieres añadir un idioma); además [p25.es.md](docs/p25.es.md), [factory-calibration.es.md](docs/factory-calibration.es.md), [voice-delay.es.md](docs/voice-delay.es.md) y [roadmap.es.md](docs/roadmap.es.md) |
| `tools/backup/` | `dm32_dump.py`: herramienta de copia de seguridad / escritura a través del bootloader del chip (y `dumper/`, que se envía al radio) |
| `tools/debug/` | Actualización por cable `fw_update.py` (y `updater/`), comandos de depuración `dm32dbg.py`, capturas de pantalla `fshot.py`, simulación de teclas `fkey.py`, nivel del micrófono `miclevel.py`, etc. |
| `tools/fonts/` | Conversión de fuentes (`mkfont.py`), archivos de fuentes (`mkfont_pack.py` → `build/cjk.bin`, escritos por el CPS; publicados junto con los idiomas en [opendmr-languages](https://github.com/va3bpf/opendmr-languages)) |
| `tools/text/` | Scripts generadores de las tablas de texto de la interfaz y archivos de idioma originales (de OpenGD77) |
| `tools/satellite/` | Escritura de elementos orbitales de satélites aficionados (`write_keps.py`) |
| `tools/ids/` | Base de datos de IDs DMR con ubicaciones (`id_db.py`: se genera a partir de la lista de RadioID y se escribe por el cable; tabla de países integrada en el firmware) |
| `tools/release/` | Script de lanzamiento `make_release.py` |

---

## Compilación

1. Obtén el código fuente (el vocoder y P25 son submódulos):

   ```powershell
   git clone --recursive https://github.com/va3bpf/OpenDMR.git
   ```

   La rama predeterminada es la de desarrollo `develop`; para el código de las versiones publicadas añade `-b main` (o `-b v<versión>`).
   Si ya clonaste el repositorio, ejecuta `git submodule update --init` en la raíz.

2. La cadena de herramientas (no incluida en el repositorio): **Xuantie-800 GCC 13.3.0 (csky-elfabiv2)**, incluida en C-Sky Development Suite (CDS) 5.2.21;
   descárgala (tras registrarte) de <https://www.xrvm.cn/community/download?versionId=4498138066258563072>.
   Coloca la carpeta MinGW del CDS en `toolchain/`, en la raíz del repositorio, de modo que existan `toolchain/MinGW/csky-elfabiv2-tools/bin` y
   `toolchain/MinGW/msys/1.0/bin` (make).

3. Añade esos dos directorios al PATH y ejecuta `make` en `src/`:

   ```powershell
   $env:PATH = "$PWD\toolchain\MinGW\csky-elfabiv2-tools\bin;$PWD\toolchain\MinGW\msys\1.0\bin;$env:PATH"
   cd src; make
   ```

   El resultado es `src/build/opendmr.bin` (además de `.elf`, `.map` y `opendmr_BFUV32.bin`, con la cabecera del modo de actualización de fábrica).
   El vocoder se compila directamente desde `vocoder/c/ambe/` mediante `src/Makefile`. Archivo de fuente china: `py tools/fonts/mkfont_pack.py` → `tools/fonts/build/cjk.bin`; los idiomas y las fuentes los escribe el CPS
   (o `tools/lang/lang_tool.py`), consulta [docs/i18n.en.md](docs/i18n.en.md).

## Flasheo (durante el desarrollo)

Sustituye `COM6` en los comandos por el puerto de tu cable de programación: conecta el cable y comprueba el puerto COM en «Administrador de dispositivos → Puertos (COM y LPT)».

- Primera instalación, o radio que no arranca: `dm32_dump.py --write`; consulta los pasos en la sección 3 de la [guía de instalación](docs/installation.es.md). **Cada comando** sigue este orden:
   apaga el radio → ejecuta el comando → enciende el radio en menos de 30 s (sin pulsar teclas) → cuando termine, apágalo antes de ejecutar el siguiente:

   ```powershell
   py -u tools\backup\dm32_dump.py COM6 program src\build\opendmr.bin --write --start 0xC000
   ```

- Normalmente, con OpenDMR ya en funcionamiento y el cable conectado: `py tools\debug\fw_update.py src\build\opendmr.bin --port COM6`. Solo se escriben los sectores modificados (unos 35 s) y el radio se reinicia al terminar.

## Ramas y lanzamientos

- **`develop`**: rama de desarrollo, donde se integran los cambios (envía los Pull Requests a `develop`);
- **`main`**: solo para lanzamientos; una vez probado, se fusiona `develop` y cada versión se etiqueta como `v<versión>` en `main`.

```powershell
git switch main; git merge develop; git push      # antes del lanzamiento: fusionar develop en main
py tools\release\make_release.py              # compila y empaqueta dist\OpenDMR-<versión>.zip y SHA256SUMS.txt
py tools\release\make_release.py --publish    # crea además el lanzamiento de GitHub (etiqueta v<versión>; antes: gh auth login y hacer push de HEAD)
```

El paquete contiene lo que indica la tabla de la sección 1 de la [guía de instalación](docs/installation.es.md). El script se niega a empaquetar si hay cambios sin confirmar en el árbol de trabajo (el firmware muestra el commit con el que se compiló);
`--publish` solo funciona en `main` y cuando `main` ya está enviado (push).

---

## Proyectos relacionados

| Proyecto | Utilidad |
|---|---|
| [OpenGD77](https://www.opengd77.com/) | El origen de este firmware (motor DMR, punto de acceso, textos de la interfaz); su CPS escribe el codeplug |
| OpenDM32 (RA4FHE), [hilo del foro](http://infotex58.ru/forum/index.php?topic=1168.0) | El port del OpenGD77 al DM-32, referencia para las funciones |
| [rogerclarkmelbourne/DM32](https://github.com/rogerclarkmelbourne/DM32) | Scripts de copia de seguridad / escritura de la flash del DM-32 (handshake del bootloader) |
| [M7OCM/DM-32UV](https://github.com/M7OCM/DM-32UV) | Archivo del CPS y de las versiones del firmware de fábrica (para volver al firmware original) |
| [infamy/DM32-Protocol-Spec](https://github.com/infamy/DM32-Protocol-Spec) | Protocolo serie de programación del DM-32 |
| [gzalo/RadioFoundry](https://github.com/gzalo/RadioFoundry) | Otro firmware DMR de código abierto compatible con DM-32UV |

## Licencias

Cada archivo se rige por su cabecera; el texto completo está en [LICENSE](LICENSE):

| Parte | Licencia |
|---|---|
| Archivos propios (cabecera con solo `Copyright (C) 2026 Junqiang Shi, VA3BPF / BG8AM`: la mayor parte de `src/`, incluidos los reescritos que indican `After OpenDM32 ...`) y `tools/` | Licencia tipo BSD, cláusula 4: **el uso comercial requiere autorización por escrito de Junqiang Shi (VA3BPF)** |
| Código tomado de OpenGD77 (`src/dmr/hr_c7000.*`, `src/dmr/codec.*`, `src/dmr/dmr*.c/h`, `src/services/hotspot.c`, `src/hal/util.h`, con los autores originales en las cabeceras) | Licencia tipo BSD de OpenGD77, **cláusula 4: prohibido el uso comercial** |
| Archivos tomados en parte de OpenDM32 (`src/graphics/font_cjk.c`, `src/services/fm_broadcast.c`, `src/services/debug.c`; copyright de OpenDM32 contributors + Junqiang Shi) | La misma, **uso comercial prohibido** |
| `src/startup/crt0.S` | Archivo de arranque de C-SKY, sin declaración de licencia |
| `src/graphics/fonts/roboto*.c`, `src/ui/text/text*` | Datos generados (fuentes más abajo; las tablas de texto provienen de los archivos de idioma de OpenGD77) |
| `src/freertos/` | FreeRTOS, MIT |
| `vocoder/` | Propio; el decodificador está portado de mbelib (ISC). AMBE+2 es tecnología patentada de DVSI: consulta las patentes antes de cualquier uso comercial |
| `p25/` | Propio; la decodificación de parámetros IMBE y las tablas se portaron de mbelib, las posiciones en las tramas de DSD (ISC). IMBE también es tecnología de DVSI, igual que arriba |
| `ysf/`, `src/services/ysf_*` | Propios, basados en las «Amateur Radio Digital Standards» públicas de Yaesu; de MMDVMHost y otras implementaciones abiertas solo se leyeron los hechos (números, tablas), no el código. La voz YSF usa AMBE+2, como en `vocoder/` |
| `nxdn/`, `src/services/nxdn_*` | Propios, basados únicamente en la especificación pública NXDN TS 1-A, sin código de terceros. La voz NXDN usa AMBE+2, como en `vocoder/` |
| Fuentes `tools/fonts/ttf/` | Roboto Condensed y Noto Sans SC, ambas bajo SIL Open Font License 1.1 (los textos de licencia están en la misma carpeta) |

Por tanto, actualmente el firmware en su conjunto **no se puede usar comercialmente**: para ello haría falta, como mínimo, reescribir el motor DMR y el punto de acceso, y comprobar las patentes de AMBE+2.

## Apoyar el proyecto

OpenDMR es un proyecto gratuito desarrollado en el tiempo libre; su desarrollo y prueba requieren mucho tiempo y gastos en herramientas de IA. Si te resulta útil, puedes hacer una donación para ayudar a mantenerlo y añadir funciones nuevas.

- **WeChat**: escanea el código de aprecio que aparece abajo
- **Ko-fi** (tarjetas de crédito, etc.; para usuarios fuera de China): <https://ko-fi.com/opendmr>

<p align="center">
  <img src="docs/donate/wechat.jpg" width="240" alt="Código de aprecio de WeChat">
</p>

<a href="https://ko-fi.com/opendmr"><img src="https://ko-fi.com/img/githubbutton_sm.svg" alt="Apoya OpenDMR en Ko-fi"></a>

## Agradecimientos

RA4FHE (Alexey), el autor de OpenDM32, declaró en el foro que el código puede distribuirse y modificarse libremente.
Gracias a Roger Clark VK3KYY, Kai Ludwig DG4KLU y a todos los autores de OpenGD77, a andynvkz (OpenUV008, herramientas de flash) y a todos los participantes del hilo del foro del DM-32.
