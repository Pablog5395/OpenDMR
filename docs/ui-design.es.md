# Diseño de la interfaz de usuario del DM-32UV

Español: [ui-design.es.md](ui-design.es.md) · English: [ui-design.en.md](ui-design.en.md) · 中文：[ui-design.md](ui-design.md).

Estado: **implementado; este documento coincide con el firmware** (2026-11-15, commit del firmware 9aff18c).

> Las secciones 1 a 5 se implementaron primero en el firmware ucos (OpenDM32 de RA4FHE, `firmware/dh4570_IAP`) y el firmware actual (`src/`) las conserva. La sección 6 corresponde a la implementación de `src/`.

Las capturas y el [manual de usuario](manual.es.md) son del mismo conjunto (`docs/manual/zh/`, `docs/manual/en/`, capturas reales de este firmware tomadas con `tools/debug/fshot.py`) y todas usan el tema visual «Mar profundo».

## 1. Por qué cambiar

La interfaz original venía de OpenGD77 y estaba pensada para una pantalla pequeña de 160×128; en la pantalla vertical de 240×320 del DM-32UV se estiraba (×1.5 en horizontal, ×2.5 en vertical), con letras altas y estrechas; solo había unas pocas fuentes bitmap de ancho fijo y no había chino. Ahora se redibuja a la resolución nativa de 240×320, con un estilo inspirado en las radios Motorola (series XPR / SL).

## 2. Principios

- **Rápida**: entrar directamente en la pantalla de canal al arrancar, cortar la alimentación en cuanto se hayan guardado los datos, sin esperas fijas ni animaciones decorativas;
- **Lo adicional se hace opción y está desactivado por defecto** (pantalla de arranque, melodía de arranque, etc.);
- **Jerarquía de información**: nombre del canal > frecuencia > estado; el estado se muestra con iconos y colores, no con una cadena de abreviaturas en inglés;
- **El color tiene significado**: el color solo indica estado (acento = seleccionado/actual, verde = recepción, rojo = transmisión, ámbar = advertencia); los valores concretos los decide el tema visual (4.1);
- **Los valores solo se cambian con las teclas izquierda/derecha y el knob**: la tecla de menú abre y confirma, pero no cambia el valor de los ajustes;
- **Interfaz en chino e inglés**, se ha eliminado el ruso; los nombres de canal y de la agenda admiten chino;
- **Escribir poco en la pantalla**: cada escritura en la pantalla deja algo de interferencia en el audio FM (véase 6.1); la interfaz solo envía lo que ha cambiado.

## 3. Teclas

El DM-32UV no tiene tecla naranja.

| Tecla | Acción |
|---|---|
| Tecla izquierda | Menú / OK (entrar, confirmar, seleccionar); en la pantalla principal **pulsación corta = menú de esa pantalla (menú rápido), pulsación larga = menú principal**; no cambia valores |
| Tecla derecha | Volver / Inicio (subir un nivel, borrar un dígito; en la pantalla principal regresa a la pantalla de inicio) |
| Teclas arriba/abajo, knob | Cambiar de canal, moverse por las listas; cambiar la frecuencia en el VFO |
| SK1 pulsación simple | Radio FM |
| SK1 + * | Cambiar entre FM y DMR en el VFO |
| SK2 + izquierda / derecha | Bajar / subir la potencia (mantener SK2 y pulsación larga de derecha lleva directamente al nivel máximo) |
| SK2 + arriba / abajo | En el VFO, elegir cambiar la frecuencia de recepción (arriba) o la de transmisión (abajo) |
| SK1 + SK2 (VFO) | Mientras se mantienen pulsadas, intercambian las frecuencias de recepción y transmisión |
| PTT | Transmitir |

Las dos etiquetas de la barra inferior corresponden a la tecla izquierda y a la derecha e indican la acción concreta de esas teclas en esa pantalla (seleccionar, confirmar, guardar, modificar, volver…). Cuando la tecla izquierda no tiene nada que hacer no se escribe etiqueta: si la fila actual de una lista de ajustes es un valor (interruptor, opción, número), la tecla izquierda no tiene etiqueta. En la pantalla principal en espera no se muestran etiquetas de teclas; la barra inferior muestra el modo, la potencia, el ancho de banda o el código de color.

## 4. Normas visuales

Todas las medidas son píxeles reales de la pantalla (240×320) y las capturas también están a 1:1.

### 4.1 Colores

| Rol (`THEME_COLOUR_`) | Uso | Mar profundo | Luz solar |
|---|---|---|---|
| `BACKGROUND` | Color de fondo de toda la pantalla | #07131F | #FFFFFF |
| `LINE` | Separadores de la zona principal, huecos de las barras de progreso | #1C3448 | #7A8696 |
| `OFF` | Apagado: segmentos de señal, huecos del medidor S, dígitos aún no introducidos | #24425A | #C2CAD3 |
| `TEXT_DIM` | La otra vía de la escucha doble; segmentos de señal apagados (en el tema «Luz solar» usa el color de línea) | #8FB0C9 | #2E3A48 |
| `TEXT_LABEL` | Nombres de zona, etiquetas, unidades, localidad | #CFE3F1 | #101820 |
| `TEXT_SECOND` | Frecuencia, grupo de llamada | #F4FAFF | #000000 |
| `TEXT` | Nombre del canal, indicativo, valores importantes | #F4FAFF | #000000 |
| `ACCENT` | Seleccionado / actual: fila actual de la lista, etiqueta de modo, etiqueta PTT | #00B4D8 | #B0420A |
| `RX` | Recepción: toda la barra de estado durante la recepción, medidor S, etiqueta RX | #9BE15D | #009E4A |
| `TX` | Transmisión: barra de estado durante la transmisión, etiqueta TX | #FF5D5D | #E0102E |
| `WARNING` | Advertencia: batería baja, escaneo, tiempo de espera por agotarse | #FFC145 | #8A5600 |
| `WHITE` | Texto sobre los bloques de recepción, transmisión y advertencia | #FFFFFF | #FFFFFF |
| `ON_ACCENT` | Texto sobre el bloque de acento | #04111C | #FFFFFF |
| `PANEL` | Franja: barra de estado, cabecera de lista, barra inferior | #0E2A44 | #0B3D91 |
| `PANEL_TEXT` | Texto sobre la franja | #F4FAFF | #FFFFFF |
| `PANEL_LABEL` | Etiquetas sobre la franja | #C2DEF2 | #D4E2F8 |

Estos 16 colores son toda la paleta: cada píxel del framebuffer guarda 4 bits, un índice de color; el antialiasing no ocupa colores propios, se busca en una tabla de mezcla según el color de frente, el de fondo y el nivel. Cambiar de tema visual es cambiar la paleta (`graphics/theme.c`). Un tema por archivo (`graphics/themes/`, registrado en la lista de `themes.c` y compilado), y el usuario elige el tema visual completo en los ajustes de pantalla, sin cambiar colores sueltos:

![Seis temas visuales](manual/themes.png)

| Tema visual | Oscuro/claro | |
|---|---|---|
| Mar profundo | Oscuro | Fondo azul marino, franja azul mar, acento cian brillante; tema nocturno predeterminado |
| Luz solar | Claro | Para exteriores: fondo blanco puro, texto negro, todos los niveles más oscuros, legible con luz intensa; tema diurno predeterminado |
| Cielo despejado | Claro | Fondo blanco, franja azul royal, acento naranja |
| Grafito y naranja | Oscuro | Gris grafito con naranja |
| Ámbar de visión nocturna | Oscuro | Ámbar sobre negro, preserva la adaptación a la oscuridad |
| Alto contraste | Claro | Fondo blanco, texto negro, franja negra, acento amarillo brillante |

- **Automático** (predeterminado): del amanecer al atardecer usa el primer tema claro de la lista y por la noche el primer tema oscuro. Da prioridad a la posición GPS y, si no hay, a la guardada. Sin posición cambia según la hora local 07:00–19:00; sin un reloj válido usa el tema oscuro;
- **Poco gris**: esta pantalla es pequeña, de baja resolución y poca luminancia, y el texto gris cuesta leerlo. El texto secundario (frecuencia, grupo de llamada) usa el mismo color que el principal y las etiquetas solo un tono más tenues; el texto de 22 px o menos no lleva antialiasing (`fb_set_solid_levels()`: una cobertura de la mitad o más se dibuja con el color del carácter, de lo contrario no se dibuja) y las letras grandes de más de 32 px conservan el antialiasing; el texto sobre los bloques de acento, recepción, transmisión y advertencia también es sólido (`fb_set_solid_backgrounds()`);
- Los temas claros están pensados para exteriores: en esta pantalla transmisiva un fondo oscuro apenas se ve a la luz del sol (probado al aire libre), así que el contraste del texto debe ser lo más alto posible;
- Los iconos y el texto de la franja usan los colores propios de la franja (`PANEL_TEXT`, `PANEL_LABEL`), para que no haya texto gris sobre fondo gris.

### 4.2 Fuentes

- Dígitos e inglés: Roboto Condensed, generada con `tools/fonts/mkfont.py`, 16 niveles de gris, en la flash del programa; al dibujar, hasta 22 px no se usan los niveles de gris (véase 4.1);
- Chino: Noto Sans SC (Source Han Sans) recortado a GB2312, generado con `tools/fonts/mkfont_pack.py`: 17 px (todo GB2312) y 32 px en negrita (3755 caracteres comunes), antialiasing de 4 bits; es un único archivo de fuente (2.6 MB) que el CPS escribe en la flash de datos (docs/i18n.es.md);
- Tamaños habituales: 13 (barra de estado, barra inferior, unidades), 17 (listas, etiquetas), 20 (frecuencia, grupo de llamada), 32~44 en negrita (nombre del canal, indicativo, temporizador, frecuencia grande).

### 4.3 Esqueleto de la disposición

```
y=0   ┌──────────────────────────────┐
      │ barra de estado (franja)       │ segmentos de señal · ranura temporal · código de color …… escaneo · GPS · hora · batería
      │                              │ verde entera al recibir; roja entera al transmitir, icono de TX en lugar de los segmentos
      │ zona principal, 12 px a cada lado │ se conservan los separadores de la zona principal
      │                              │
      │ barra inferior (franja)        │ etiqueta de modo · potencia · ancho de banda/código de color, o etiquetas de teclas
y=320 └──────────────────────────────┘
```

La barra de estado, la cabecera de las listas y la barra inferior son la franja del tema visual: se distinguen de la zona principal por el color, sin líneas divisoras. La barra de estado y la cabecera miden siempre 32 filas de alto; al ponerse verdes o rojas no ocupan más filas por debajo; al transmitir solo se sustituyen los segmentos de señal por el icono de transmisión y todo lo demás permanece en su sitio. Las pantallas de lista (menús, ajustes) no tienen barra de estado de señal: arriba muestran el título y la posición (`4/9`). Las pantallas principales (canal, VFO, recepción DMR, escucha doble) usan todas el mismo medidor S compacto: una fila, el valor S y los segmentos.

## 5. Pantallas

### 5.1 Canal (DMR en espera)

![Canal](manual/zh/channel-idle.png)

- Barra de estado: segmentos de señal, `TS1`, `CC1`, hora, batería;
- Zona principal: nombre de zona y posición (`Zone1 1/1`) → nombre del canal en grande → frecuencia → separador → grupo de llamada → en los canales DMR / P25, los dos últimos llamantes de «Últimas escuchas» del mismo modo (indicativo y nombre, su TG o `PC`, hace cuánto tiempo; se puede desactivar en los ajustes de pantalla) → medidor S compacto (siempre visible al recibir, el valor se pone verde cuando se abre el squelch);
- Barra inferior: etiqueta `DMR` (color de acento), potencia, ancho de banda.

### 5.2 VFO

![VFO](manual/zh/vfo-idle.png)

- Primera fila: `VFO A` (17 px en negrita), paso;
- Las frecuencias de recepción y transmisión tienen el mismo tamaño (42 px en negrita, 5 decimales), cada una con su etiqueta `RX` (fondo verde) / `TX` (fondo rojo) a la derecha y `MHz` debajo;
- La frecuencia que se está cambiando usa el color de texto principal y la otra el de texto secundario; el dígito que modifica el paso lleva una línea debajo en el color RX / TX, de modo que la línea indica a la vez qué frecuencia se cambia y de cuánto es el paso; **SK2 + arriba / abajo** elige cambiar la recepción o la transmisión, las teclas arriba/abajo y el knob lo cambian según el paso y los dígitos se introducen directamente;
- Bajo el separador: el grupo de llamada en DMR y los subtipos (CTCSS / DCS) en FM; medidor S compacto;
- Barra inferior: modo, potencia, ancho de banda.

### 5.3 Recepción DMR

![Recepción DMR (canal)](manual/zh/channel-idle.png) ![Recepción DMR (VFO)](manual/zh/vfo.png)

- La barra de estado entera en verde (su texto, segmentos e iconos en color oscuro con los temas oscuros y en blanco con los claros, según el contraste); sigue mostrando la ranura temporal y el código de color;
- Primera fila: nombre del canal o del VFO (17 px en negrita, mismo tamaño y posición que `VFO A` en la pantalla VFO), a la derecha el DMR ID del interlocutor;
- Indicativo en grande (44 px en negrita; el DMR ID si no está ni en la base de ID ni en los contactos) → nombre (22) → ciudad, estado/provincia (20, color de texto secundario) → país (20) → posición (icono de ubicación; se enciende si la llamada incluye datos GPS, con distancia y dirección);
- Cada fila tiene su sitio fijo y se deja vacía si se desconoce el dato: si la posición llega a mitad de la llamada, las demás filas no se mueven;
- Separador → grupo de llamada → medidor S compacto; la barra inferior es la misma que en espera (modo, potencia, ancho de banda);
- Los nombres y las localidades salen de la base de ID local del equipo (la escribe `tools/ids/id_db.py`, con una base en formato OpenGD77 como respaldo); la ciudad y el estado/provincia se pueden ocultar en los ajustes de pantalla (localidad del interlocutor); el país siempre se muestra (sin base de ID se deduce de los tres primeros dígitos del ID).

### 5.4 Transmisión

(No hay captura de la pantalla de transmisión.)

- Barra de estado entera en rojo, el icono de transmisión sustituye a los segmentos de señal y nada más se mueve (en DMR siguen visibles la ranura temporal y el código de color);
- Zona principal: a quién se llama (`Llamada de grupo` + grupo de llamada, o zona + canal/VFO) → canal y frecuencia → temporizador grande (si hay tiempo de transmisión: tiempo restante y «Quedan m:ss», con una barra debajo que se vuelve amarilla al entrar en el aviso de tiempo agotado; si no lo hay: tiempo transcurrido transmitiendo) → nivel del micrófono en 8 segmentos;
- Barra inferior: modo, potencia, código de color en DMR / ancho de banda en FM;
- Repetidor: al despertarlo muestra «Despertando el repetidor»; si el repetidor no responde, «Sin repetidor»; los avisos de fuera de banda, solo recepción, tiempo agotado y sin repetidor permanecen hasta soltar el PTT.

### 5.5 Escucha doble

![Escucha doble](manual/zh/dual-watch.png)

- Dos vías, cada una puede ser **cualquier canal o VFO** y las dos pueden ser el mismo; **no hay vía principal ni secundaria y no se llaman A/B**;
- Se activa y se añaden vías desde el menú rápido; se conserva al apagar;
- Dos paneles, cada uno con: nombre (canal o VFO), modo y potencia, frecuencias de recepción y transmisión (`RX` / `TX` en letra pequeña y gris, ambas frecuencias en color normal);
- La vía que transmite lleva una etiqueta `PTT` (fondo de color de acento) arriba a la derecha, sin otro fondo;
- La vía que está recibiendo: una línea verde a la izquierda y el medidor S en la última fila;
- Al recibir una llamada DMR: el indicativo del interlocutor sustituye al nombre grande, el nombre del canal/VFO pasa a la cabecera del panel y el ID aparece arriba a la derecha; sin indicativo, el grande es el ID;
- Al transmitir: sigue automáticamente a la última vía escuchada y las teclas arriba/abajo permiten elegir la vía de transmisión; la tecla de volver regresa a la escucha simple; teclas programables Menú / Volver.

### 5.6 Menús y ajustes

![Menú principal](manual/zh/main-menu.png) ![Opciones](manual/zh/options.png) ![Ajustes generales](manual/zh/general-options.png)

- Barra de título (franja): nombre y posición (`1/11`);
- Cada fila de la lista: icono (menú principal, opciones) + nombre, con el valor actual a la derecha; 7 filas por pantalla;
- La fila actual lleva el fondo entero en color de acento y el texto sólido en `ON_ACCENT`;
- Los valores (interruptores, opciones, números) solo se cambian con las teclas izquierda/derecha y el knob, no con la tecla de menú;
- Si el nombre y el valor no caben: primero el valor se reduce un tamaño (17 px, misma línea base); si sigue sin caber se reduce también el nombre y solo al final se trunca el nombre; las combinaciones de teclas en los ajustes de teclas siempre van un tamaño más pequeñas (`small_value`), igual en toda la página;
- Tecla izquierda en la barra inferior: `Seleccionar` en las filas que abren un submenú o una pantalla, sin etiqueta cuando la fila actual es un valor; `Guardar` en los detalles del canal y `OK` en el menú rápido; tecla derecha `Volver`.

Del mismo estilo: zonas, contactos, agenda, contactos DTMF, ajustes de radio, ajustes de pantalla, ajustes de sonido, ajustes de APRS, detalles del canal y edición de contactos (capturas en el [manual de usuario](manual.es.md)). El idioma y el tema visual son una fila de Opciones y de Ajustes de pantalla y se eligen con las teclas izquierda/derecha.

### 5.7 Menús rápidos (pulsación corta de la tecla de menú en una pantalla principal)

![Menú rápido del canal](manual/zh/channel-menu.png) ![Menú rápido del VFO](manual/zh/vfo-menu.png)

Escucha doble, añadir a la escucha doble, canal ↔ VFO, filtros, filtro DMR; en el VFO también enlace de frecuencia, intercambio de recepción/transmisión y copia.

### 5.8 Otras pantallas

| Pantalla | Captura | Notas |
|---|---|---|
| Información de la radio | ![](manual/zh/radio-info.png) | Batería, hora, fecha, posición, curva de batería; hora/fecha/posición con el control de entrada de dígitos |
| Intensidad de señal | ![](manual/zh/rssi.png) | dBm en grande, medidor S, frecuencia y modo |
| Últimas escuchas | ![](manual/zh/last-heard.png) | Dos filas por entrada: ID/indicativo, grupo de llamada y ranura temporal, hace cuánto tiempo |
| Entrada de números | ![](manual/zh/number-entry.png) | `#` cambia entre TG / PC / llamada general / contacto |
| Información del firmware | ![](manual/zh/firmware-info.png) | Versión, fecha de compilación, chip, modelo, créditos |
| GPS | ![](manual/zh/gps.png) | Vista del cielo (GPS en azul, BeiDou en amarillo, rellenos al recibirlos), latitud y longitud, número de satélites, altitud, hora UTC y local; OK activa/desactiva el GPS |
| Satélites aficionados | ![](manual/zh/satellite.png) | Si no hay posición configurada, primero se pide; después, lista de pasos y detalle del paso (trayectoria en coordenadas polares, frecuencias corregidas por Doppler) |
| Radio FM | ![](manual/zh/fm-radio.png) | Frecuencia en grande, nombre RDS de la emisora, escala de 87~108 MHz, texto RDS; knob de 100 kHz, # / * para buscar emisora |

## 6. Implementación (el marco de interfaz de `src/`)

El aspecto es el diseño de las secciones 1 a 5; la estructura del código no copió el `menuSystem.c` de OpenGD77 ni sus archivos de menú (38.000 líneas), sino que se escribió un marco de interfaz reducido y orientado a eventos (`src/ui/`) y las pantallas (`src/app/`) se reescribieron sobre él; el proyecto original solo sirve de referencia de funciones y textos.

### 6.1 Objetivos

1. **Orientado a eventos**: sin teclas ni cambios de datos, el código de la interfaz no ejecuta ni una línea.
2. **La pantalla solo describe «cómo debe ser ahora»**: en cada redibujado se dibuja la pantalla completa en el framebuffer; el framebuffer compara y envía solo lo que ha cambiado (reglas del estilo de código y del documento de arquitectura). La interfaz no guarda «qué hay que redibujar».
3. **Menús y ajustes descritos con tablas**: la mayoría de los menús de ajustes son solo una tabla (nombre, icono, valores, cómo cambiarlos) y no hace falta un archivo por menú.
4. **Pequeño**: el objetivo inicial del marco es menos de 1000 líneas.

### 6.2 Composición

```
Servicio de entrada services/input    Matriz de teclas, teclas laterales y PTT explorados cada 10 ms (las líneas de fila se comparten con la LCD, no se pueden usar interrupciones);
                                      antirrebote, pulsación larga, repetición, combinaciones de teclas; el knob se cuenta por una interrupción de 1 ms y solo emite evento si hay un cambio
         │ ui_event_t (cola de FreeRTOS)
         ▼
Tarea de UI ui/ui.c                   Bloqueada en la cola de eventos; entrega el evento a la pantalla superior de la pila; si hace falta redibuja la pantalla completa y llama a fb_flush()
         │
         ├── Pila de pantallas        ui_push() / ui_pop() / ui_replace() / ui_home(), como máximo 8 niveles
         ├── Pantalla de lista ui/list.c  Menús y ajustes: descritos por una tabla ui_list_t
         ├── Burbuja de aviso ui/notice.c ui_notify(): la puede enviar cualquier tarea, se dibuja sobre la pantalla superior de la pila y se cierra al vencer el tiempo o al pulsar cualquier tecla
         ├── Cuadro de mensaje ui/message_box.c Preguntas que exigen respuesta y resultados de operaciones: se apila como una pantalla
         └── Texto ui/text.c           ID de texto → texto en el idioma actual (chino, inglés)

Los cambios de datos (batería, minuto de la hora, señal…) los emiten los servicios como eventos UI_EVENT_DATA y la pantalla decide con ellos si debe redibujar.
```

### 6.3 Eventos

```c
typedef enum {
    UI_EVENT_KEY_PRESS,   // key: pulsación
    UI_EVENT_KEY_LONG,    // mantenida más tiempo que el umbral de pulsación larga (ajuste keypad_timer_long)
    UI_EVENT_KEY_REPEAT,  // tras la pulsación larga, se repite con el intervalo de repetición (ajuste keypad_timer_repeat)
    UI_EVENT_KEY_RELEASE, // suelta; long_pressed: si ya se había enviado LONG antes
    UI_EVENT_ROTARY,      // steps: positivo en sentido horario
    UI_EVENT_DATA,        // what: qué clase de dato ha cambiado (batería, hora, señal, estado de recepción……)
    UI_EVENT_TIMER,       // ha vencido un temporizador que pidió la propia pantalla
    UI_EVENT_NOTICE,      // burbuja de ui_notify(): la gestiona la propia tarea de UI, las pantallas no la reciben
} ui_event_type_t;

typedef struct {
    ui_event_type_t type;
    uint8_t key;          // UI_KEY_x: 18 teclas del teclado, SK1, SK2, PTT
    uint8_t modifiers;    // SK1 / SK2 mantenidos al pulsar (combinaciones: SK2 + izquierda / derecha = potencia)
    int16_t steps;
    uint16_t what;
} ui_event_t;
```

### 6.4 Pantallas

```c
typedef struct ui_screen {
    void (*enter)(void *arg);              // entrar (al apilar o al volver a ser la pantalla superior)
    void (*leave)(void);                   // salir
    bool (*handle)(const ui_event_t *ev);  // gestionar eventos; devuelve true: hay que redibujar
    void (*draw)(void);                    // dibujar la pantalla completa en el framebuffer (barra de estado, contenido, barra inferior)
    const codeplug_channel_t *(*channel)(void); // el canal en el que debe estar el receptor, calculado a partir de los datos actuales de la pantalla; NULL: usar el de la pantalla inferior
} ui_screen_t;
```

- Al entrar en una pantalla, al volver a ser la superior y cuando `handle()` devuelve true se dispara un redibujado: limpiar el framebuffer → `draw()` → capas superpuestas → `fb_flush()`.
- La pantalla no lee teclas directamente ni aplica retardos por su cuenta; si necesita temporización se la pide al marco (`ui_timer_start(ms)`) y recibe `UI_EVENT_TIMER` cuando vence.
- Las pantallas principales (canal, VFO) están en el fondo de la pila; `ui_home()` vuelve a ellas.
- El marco gestiona también el canal del receptor, igual que la visualización: la pantalla solo cambia sus datos y no llama a `radio_set_channel()`. Después de gestionar cada evento (incluidas las operaciones de apilar, desapilar y reemplazar realizadas dentro de `handle()`), el marco busca desde la pantalla superior hacia abajo la primera que tenga `channel()` y entrega el canal calculado al receptor (`ui_tune()`); si el canal no ha cambiado, el receptor no hace nada. Las pantallas de menú no tienen `channel()` y usan el canal que calcula con sus datos más recientes la pantalla principal inferior, así que lo que se cambia en el menú surte efecto enseguida. Las pantallas con `channel()`: canal, VFO, escucha doble y satélites (tras abrir un paso determinado); el punto de acceso (hotspot) devuelve `UI_CHANNEL_KEPT` y lo sintoniza el propio servicio de hotspot; `UI_CHANNEL_UNDER` indica que en ese momento se usa el canal de la pantalla inferior. Antes de transmitir, `tx_screen_open()` llama una vez a `ui_tune()`.

### 6.5 Pantalla de lista (menús y ajustes)

Siete filas por pantalla, fila actual con fondo de acento, cabecera con el nombre y la posición, y barra inferior con la acción de las teclas izquierda y derecha (véase 5.6). Una tabla describe un menú:

```c
typedef enum {
    UI_ITEM_SCREEN, // abre otra pantalla (target NULL: página «sin implementar»)
    UI_ITEM_LIST,   // abre un submenú (otra ui_list_t)
    UI_ITEM_BIT,    // un bit de un valor de los ajustes: activado / desactivado (se puede invertir, p. ej. «todos los LED apagados»)
    UI_ITEM_CHOICE, // un byte entre varias opciones
    UI_ITEM_NUMBER, // 8 dígitos: mínimo, máximo, paso, paso 1 por debajo de cierto valor, unidad, 0 se muestra como «off»
    UI_ITEM_CUSTOM, // el resto: format() para mostrar, change(dirección, combinación) para cambiar; solo si no hay change() se usa select() (abre pantalla)
} ui_item_type_t;

typedef struct {
    text_id_t label;     // ID de texto
    icons_id_t icon;     // ICONS_x, ICONS_COUNT significa que no hay
    ui_item_type_t type;
    const void *target;  // pantalla / submenú / descripción del ajuste
    void *arg;
} ui_item_t;
```

Los valores se muestran a la derecha de la fila. Teclas:

| Tecla | Acción |
|---|---|
| UP / DOWN | Moverse (continuo al mantener pulsada) |
| LEFT / RIGHT | Disminuir / aumentar el valor del elemento actual (continuo al mantener pulsada) |
| Knob | Solo ajusta el valor, no mueve la selección; no hace nada si el elemento actual no tiene valor |
| Tecla izquierda (menú) | Solo abre submenús / pantallas; los interruptores, opciones y números no se cambian con ella (por eso la barra inferior no pone «Seleccionar», `item_selectable()`) |
| Tecla derecha (volver) | Vuelve al soltarla; pulsación larga: vuelve a la pantalla principal |

En las pantallas principales de canal y VFO: **la pulsación corta de la tecla izquierda abre el menú de esa pantalla** (menú rápido, cuyo primer elemento son los detalles del canal) y **la pulsación larga abre el menú principal**; SK2 + tecla izquierda entra directamente en los detalles del canal. Los elementos relacionados con el canal actual solo están en el menú de esa pantalla; el menú principal solo contiene los globales.

Los menús recuerdan la posición (`ui_list_recall()` / `ui_list_remember()`): cada menú (pantalla de lista, menú rápido de canal / VFO) recuerda el elemento seleccionado mediante el hash de su título en inglés, durante toda la sesión de encendido; al activar «Ajustes generales → Recordar posición del menú» (desactivado por defecto), al apagar se escribe en el bloque de datos personalizados 0x4D454E55 y la posición sigue disponible después de reiniciar.

Los cambios se escriben enseguida en `settings` (memoria) y se anota que «hay cambios»; al salir de la lista se llama a `settings_save_if_changed()`. Al apagar, la interrupción solo envía una petición (power.c) y la tarea de entrada guarda primero y luego corta la alimentación; si en 2 segundos no se ha cortado, la interrupción lo hace por su cuenta.

### 6.6 Textos

- El firmware solo incluye el inglés: `src/ui/text/text_en.c` y la enumeración de IDs de texto `text.h`, generados por `tools/text/gen_text.py` a partir de `tools/text/languages/en.json`. Los demás idiomas son archivos de idioma que el CPS escribe en la radio (`zh.json`, `es.json`…, véase docs/i18n.es.md).
- Para añadir una cadena: escribirla en `en.json` (y en los demás archivos de idioma si se conoce la traducción) y ejecutar `gen_text.py`.
- Máximo 25 bytes (8 caracteres chinos); lo que excede lo recorta el control.

### 6.7 Tareas

| Tarea | Prioridad | Qué hace |
|---|---|---|
| input | 3 | Explora las teclas cada 10 ms y envía eventos a la cola de UI si hay cambios |
| ui | 2 | Espera eventos, los gestiona y redibuja |

Las demás tareas (radio, hotspot, gps…) envían `UI_EVENT_DATA` con `ui_post()` y `what` indica qué ha cambiado. La función registrada con `ui_set_event_hook()` ve cada evento antes que la pantalla superior de la pila; sirve para apilar una pantalla por encima de todas (`screen_hooks()` en `app/main.c`: la pantalla del hotspot se apila cuando llega el equipo anfitrión y la pantalla de programación del codeplug se apila cuando el CPS empieza a leer o escribir la tabla de códigos).

### 6.8 Capturas

```
py tools/debug/fshot.py shot.png      # leer el framebuffer y guardarlo como PNG (ampliar ×2)
py tools/debug/fkey.py down green     # enviar eventos de tecla a la cola de UI; con fshot permite capturar pantalla a pantalla sin tocar la radio
```

## 7. Problemas detectados en las capturas de la versión ucos (pendientes de corregir; hay que confirmarlos uno a uno en el firmware actual)

- **Menús rápidos en inglés**: «Add to dual watch» y «Replace VFO B» se solapan (en chino no);
- **Inglés que queda en la interfaz china**: `Tx <--> Rx`, `Rx --> Tx`, `Tx --> Rx` en el menú rápido y las etiquetas `RX` / `TX` del VFO;
- **Medidor S durante la recepción DMR**: el valor marca S7 pero los segmentos de abajo no se encienden o solo se encienden 4; el valor y los segmentos no coinciden (puede que se estuviera redibujando al capturar, hay que comprobarlo en la radio);
- **Aviso de bloqueo de pantalla**: es una franja sobre la barra inferior, aparece poco tiempo y no se llegó a capturar.
