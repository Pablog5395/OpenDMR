# Estilo de codificación del firmware (src/)
Español: [coding-style.es.md](coding-style.es.md) · 中文：[coding-style.md](coding-style.md).

Este proyecto tiene sus propias convenciones de nombres y estilo de código y **no copia los nombres de archivo, los nombres de función ni el formato del proyecto original (`firmware/dh4570_IAP`)**. El proyecto original es una referencia: al portar código desde él, renómbralo y reformátalo según este documento, conservando solo el comportamiento.

El formato lo garantiza la herramienta: `clang-format -i <archivo>` (la configuración está en `.clang-format`, clang-format 19). Los nombres y las demás reglas los cumplen las personas y se comprueban en la revisión de código.

## 1. Archivos y directorios

- Nombres de archivo en minúsculas, con guiones bajos entre palabras: `cable_link.c`, `status_bar.c`, `roboto17_bold.c`.
- El nombre indica la finalidad; no se usan claves de chip ni nombres históricos: el controlador de pantalla se llama `panel.c`, no `HX8353E.c` (el chip real usa el juego de comandos ST7789).
- Cada `.c` tiene un `.h` del mismo nombre; el encabezado solo contiene la interfaz pública.
- Los directorios siguen las capas (véase [architecture.es.md](architecture.es.md) sección 2) y los archivos están en la capa a la que pertenecen.
- `#include` solo lleva el nombre del archivo: `#include "panel.h"`; los directorios los proporciona `INCDIRS` en el Makefile, por lo que los nombres de archivo deben ser únicos en todo el proyecto.

## 2. Nombres

Todo en minúsculas con guiones bajos (snake_case); los nombres públicos llevan **prefijo de módulo**, que es el nombre del archivo (o su abreviatura, véase la tabla).

| Tipo | Regla | Ejemplo |
|---|---|---|
| Funciones públicas | `prefijo_acción[_objeto]` | `panel_init()`, `fb_fill()`, `keys_read_keypad()` |
| Funciones internas del módulo | `static`, pueden ir sin prefijo | `static void settle(void)` |
| Funciones de tratamiento de interrupciones | `prefijo_isr` / `prefijo_acción_isr` | `uart0_isr()`, `systime_isr()` |
| Funciones de tarea | `prefijo_task` | `cable_link_task()`, `app_ui_task()` |
| Variables globales | evitarlas en lo posible; si se usan, con prefijo | `systime_ms` |
| Variables internas del módulo | `static`, sin prefijo | `static uint32_t request_length;` |
| Tipos | `prefijo_nombre_t` | `font_glyph_t`, `fb_colour_t` |
| Valores de enumeración, macros y constantes | mayúsculas, con prefijo | `FB_WIDTH`, `KEYS_GREEN`, `BUTTONS_PTT` |
| Registros y pines (`hw.h`) | mayúsculas, agrupados por periférico | `UART0_LSR`, `PIN_PTT` |
| Protección de encabezado | `DM32_nombrearchivo_H` | `DM32_PANEL_H` |

Prefijos de módulo:

| Capa | Módulo → prefijo |
|---|---|
| hal | clock → `clock_`, gpio → `gpio_`, delay → `delay_`, irq → `irq_`, systick → `systick_`, inicialización de pines → `pins_` |
| drivers | panel → `panel_`, framebuffer → `fb_`, keys → `keys_`, rotary → `rotary_`, leds → `leds_`, backlight → `backlight_`, uart → `uart0_` |
| graphics | font → `font_`, font_cjk → `font_cjk_`, icons → `icons_`, draw → `draw_`, theme → `theme_`, datos de tipografías → `font_roboto17`, etc. |
| ui | widgets → nombre del widget, p. ej. `status_bar_draw()`, `list_view_draw_row()` |
| services | systime → `systime_`, power → `power_`, cable_link → `cable_link_`, debug → `debug_` |
| app | `app_` |

Las unidades se escriben en el nombre: `_ms`, `_us`, `_hz`, `_percent`: `delay_ms()`, `backlight_set_percent()`.

Los booleanos usan una pregunta o un adjetivo: `is_busy`, `down`, `cable_link_is_busy()`.

## 3. Formato (`.clang-format`)

- Indentación de 4 espacios, sin tabuladores.
- Llaves: la `{` de las funciones va en una línea aparte; la `{` de `if` / `for` / `while` / `switch` / `struct` va en la misma línea (estilo K&R / Linux).
- El cuerpo de `if`, `for` y `while` **siempre lleva llaves**, aunque tenga una sola línea.
- Ancho de línea 120.
- El `*` de los punteros queda junto al nombre de la variable: `uint8_t *data`.
- Los `case` de `switch` se indentan un nivel.

```c
void keys_init(void)
{
    for (int column = 0; column < KEYS_COLUMNS; column++) {
        gpio_input(PIN_KEY_1 + column);
    }
}
```

## 4. Comentarios

- Los comentarios van en **inglés**. La documentación (`docs/`) se escribe en chino, con traducciones al inglés y al español cuando existen.
- Cada archivo empieza con un comentario: qué es el archivo, de qué parte del proyecto original se tomó como referencia y qué datos de hardware conviene tener presentes.
  - Los **archivos reescritos para este firmware** llevan `After OpenDM32 <archivo> (<función>)`: el código es nuevo, pero el comportamiento y el orden de los registros siguen los de ese archivo de OpenDM32
    (OpenDM32 = código fuente de la versión ucos de OpenDM32 publicado por RA4FHE (`firmware/dh4570_IAP`, versión de 2025-12-28)).
  - El **código portado del proyecto original** (con una proporción alta de líneas idénticas a las del original, como `dmr/hr_c7000.c` o `services/hotspot.c`) conserva la
    nota de procedencia y el aviso de copyright originales (licencia de tipo BSD de OpenGD77, cuya cláusula 4 prohíbe el uso comercial).
- Los comentarios explican **el porqué** y los datos de hardware (pines compartidos, temporización, conclusiones de medidas), no repiten lo que hace el código.
- Las restricciones obtenidas experimentalmente se escriben allí donde se usan y se indica la procedencia; por ejemplo: «LCD_DB6/DB7 sit next to the codec microphone inputs (HR_C7000 A12/B12)».

## 5. Reglas de código

- Los enteros usan los tipos de ancho fijo de `<stdint.h>` y los booleanos `<stdbool.h>`.
- Las funciones y variables que no son públicas son siempre `static`.
- A los registros solo se accede mediante las macros de `hw.h` (`REG()`), sin direcciones literales en el código; los registros de un periférico nuevo se añaden primero a `hw.h`.
- No usar números mágicos: los pines, los bits de registro y las constantes de tiempo se definen como macros con nombre y se indica la unidad.
- El código que debe ir en RAM usa `RAM_CODE` y las constantes grandes en Flash (tipografías) usan `FLASH_CONST` (`hw.h`). Qué código debe estar en RAM, véase architecture.md sección 7.
- Las funciones de tratamiento de interrupciones: no bloquean, no esperan al tick, no activan las interrupciones; para despertar tareas solo usan las interfaces `...FromISR()` de FreeRTOS y, después, `portYIELD_FROM_ISR()`.
- Entre tareas, usar preferentemente **notificaciones de tarea** para pasar eventos y recurrir menos al sondeo.
- Sin memoria dinámica: los objetos de FreeRTOS se crean con `...Static()`.
- Las variables de estado que leen las herramientas de depuración (`dm32dbg.py mr`) pueden ser `volatile` globales, deben llevar el prefijo del módulo y comentarse en la definición explicando su significado.

## 6. Excepciones

- **Núcleo de FreeRTOS** (`freertos/*.c`, `freertos/include/`): código de terceros, se conserva tal cual, sin renombrar ni reformatear (`freertos/.clang-format` prohíbe el formateo).
- **Capa de portabilidad** (`freertos/portable/CK803/`): los nombres de función los impone el núcleo (`pxPortInitialiseStack`, `vPortYield`, `xPortSysTickHandler`…), se mantienen la nomenclatura y el formato de FreeRTOS.
- **Código de arranque** (`startup/crt0.S`) es ensamblador; las etiquetas del ensamblador se mantienen como están.
- Los símbolos exigidos por el enlazador y el código de arranque (`main`, `__start`, `g_irqvector`, `g_top_irqstack`…) conservan su nombre original.
