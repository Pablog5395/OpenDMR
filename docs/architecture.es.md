# Diseño de la arquitectura del firmware de OpenDMR
Español: [architecture.es.md](architecture.es.md) · 中文：[architecture.md](architecture.md).

Aplicable a `src/`: sustituir uC/OS-III del firmware original (código fuente de la versión ucos de OpenDM32 publicado por RA4FHE (`firmware/dh4570_IAP`, versión de 2025-12-28)) por FreeRTOS; el hardware es un Baofeng DM-32UV (SoC HR_C7000 / DH4570, CPU C-SKY CK803S, 168 MHz).

## 1. ¿Por qué cambiar?

- El 2026-11-03 se observó en el firmware original una **parada del tick del SO**: la interrupción de TIMER0 sigue normal y nuestro contador de 1 ms (TIMER2) también avanza, pero `OSTickCtr` de uC/OS quedó congelado durante varios minutos. Todas las tareas quedaron bloqueadas en `OSTimeDly(1)`; el DMR mostraba la estación llamante pero no había audio; tras la recuperación, el hotspot no recibía las transmisiones DMR y había que reiniciar.
- La cadena del tick del sistema original es larga: interrupción de TIMER0 → `OSTimeTick()` → envío a la cola de publicación diferida desde ISR de solo 10 entradas (`OS_CFG_ISR_POST_DEFERRED_EN = 1`, `OS_CFG_INT_Q_SIZE = 10`) → tarea de la cola de interrupciones → tarea del tick → despertar de las tareas en espera. Si falla cualquier eslabón de la cadena, el tick se detiene.
- La capa de portabilidad del fabricante tiene puntos sospechosos: el cambio voluntario de tarea (`__task_switch`) guarda EPSR (el valor dejado por la última excepción) en lugar del PSR de la propia tarea; la entrada a interrupción reinicia la pila de interrupciones a la cima en cada ocasión y no admite anidamiento.
- El código de aplicación de OpenGD77 estaba escrito originalmente para FreeRTOS (en el código quedan llamadas comentadas a `vTaskDelay` / `xTaskCreate`), por lo que la correspondencia es directa.

## 2. Capas

```
Capa de aplicación  UI (menús, interfaz de canal/VFO), trx (máquina de estados de recepción/transmisión), settings/codeplug, APRS, satélite...
Capa de servicios   sound (tonos de aviso, locución), cps (enlace del cable de programación, comandos de depuración), pantalla (framebuffer → LCD)
Controladores       LCD, teclado/rueda/PTT, SPI Flash, FD6818 (FM, SPI por software), HR_C7000 (DMR, audio),
                    codec AMBE, ADC (batería), UART (cable de programación, GPS)
Abstracción de HW   hw.c: relojes, multiplexación de pines, GPIO, registro de interrupciones, temporizadores
Núcleo              FreeRTOS V11.3.3 (tasks/list/queue) + capa de portabilidad portable/CK803
Arranque            startup/crt0.S: tabla de vectores, caché, copia de segmentos de datos y de código a RAM, puesta a cero de bss
```

Regla: las capas superiores solo llaman a las inferiores; la capa de controladores no usa directamente llamadas bloqueantes de FreeRTOS, la espera la decide la tarea que la invoca.

Los directorios corresponden uno a uno a las capas (los nombres, en [coding-style.es.md](coding-style.es.md)):

| Directorio | Capa | Contenido |
|---|---|---|
| `startup/` | Arranque | crt0.S (tabla de vectores, caché, copia, puesta a cero) |
| `freertos/`, `freertos/portable/CK803/` | Núcleo | núcleo de FreeRTOS, capa de portabilidad CK803 |
| `config/` | Configuración | FreeRTOSConfig.h |
| `hal/` | Abstracción de hardware | hw.h (registros, pines), hal.h (funciones), clock, gpio (incluida la configuración de pines en el arranque), delay, irq (tabla de interrupciones, excepciones), systick (tick de FreeRTOS), newlib (llamadas al sistema de libc), util.h |
| `drivers/` | Controladores | panel (inicialización de la pantalla, bus y bloqueo del bus), framebuffer (framebuffer → pantalla, solo envía las partes que cambian), uart, spi0, flash (25Q128, ventana de 7 MB), adc, rtc (I2C2), keys (teclado, teclas laterales, PTT), rotary, leds, backlight |
| `graphics/`, `graphics/fonts/`, `graphics/themes/` | Gráficos | font (tipografía occidental), font_cjk (fuente china, paso 5), draw (primitivas), icons, theme (tema → paleta de 16 colores, selecciona automáticamente claro/oscuro según la hora), themes (un tema por archivo, registrados en themes.c), datos de tipografías |
| `ui/` | Marco de interfaz | ui (eventos, tarea de UI, pila de interfaces, véase [ui-design.es.md](ui-design.es.md) sección 6), list (interfaces de lista descritas por tablas, cada menú recuerda su posición), codeplug_text (nombres GB2312 → UTF-8) |
| `ui/text/` | Texto | text.h / text_en.c / text_keys.c, generados por `tools/text/gen_text.py` a partir de en.json; los demás idiomas provienen del archivo de idioma escrito por CPS (services/language.c) |
| `ui/widgets/` | Interfaz | widgets: status_bar, channel_panel, bottom_bar (incluida la barra de teclas programables), s_meter, list_view; el resto de widgets se incorporan junto con su interfaz |
| `services/` | Servicios | input (tarea de entrada: teclado, rueda → eventos de UI), systime (contador de 1 ms, monitor), power (apagado desde el interruptor de encendido), cable_link (enlace del cable de programación), debug (comandos de depuración), settings (ajustes), codeplug (datos de canales), battery, datetime, radio (recepción/transmisión: FM, envoltorio del motor DMR, VOX, transmisión APRS), sound (tonos de aviso), vox (detección de VOX), aprs (baliza APRS), hotspot (hotspot DMR, protocolo MMDVM), gps, display (retroiluminación, tema), idle (apagado automático / bloqueo de teclado), last_heard, tones, custom_data, satellite, dmr_ids (base de datos de ID DMR: el formato de este proyecto lo escribe `tools/ids/id_db.py`, con ciudad, estado/provincia y país; el formato de OpenGD77 como respaldo), dmr_countries (prefijo de ID → país, tabla generada), extra_options (opciones fuera de la estructura de ajustes original: dirección del interlocutor, tema) |
| `dmr/` | DMR | motor HR_C7000 del proyecto original (hr_c7000.c prácticamente sin cambios), dmr_compat (interfaz que exige el motor), dmr (interrupciones, cambio de modo, estación llamante → interfaz), dmr_sound, codec AMBE |
| `app/` | Aplicación | main.c (arranque), interfaces (channel_screen…), menus (tablas de menús) |
| `docs/` | Documentación | manual de instalación, manual de usuario, arquitectura, diseño de interfaz, estilo de codificación |

## 3. Núcleo y capa de portabilidad (`freertos/portable/CK803`)

| Elemento | Diseño |
|---|---|
| Versión del núcleo | FreeRTOS V11.3.3, licencia MIT |
| Memoria | solo asignación estática (`configSUPPORT_DYNAMIC_ALLOCATION 0`), las pilas de las tareas y los TCB son arrays globales, sin heap |
| Tick | TIMER0 (número de interrupción 1, vector 33), 1 kHz, igual que el sistema original |
| Contexto | 68 bytes: r0~r13, r15, PSR, PC, igual que en la capa de portabilidad uC/OS del fabricante |
| Cambio voluntario de tarea | `vPortYield()`, guarda el contexto mediante una llamada a función y guarda **el PSR del propio llamador** |
| Cambio dentro de una sección crítica | se pospone hasta el final de la sección crítica (`vPortExitCritical`) |
| Entrada a interrupción | todas las interrupciones pasan por `VectorIrqISR`: guardar el estado en la pila de la tarea interrumpida → primer nivel cambia a la pila de interrupciones (con anidamiento, permanece en ella) → reconocer el PIC → llamar a `g_irqvector[n]` → al salir, si `xPortSwitchRequired` está activo, cambiar de tarea |
| Despertar tareas desde una interrupción | usar la familia de API `...FromISR()`; `portYIELD_FROM_ISR()` solo activa una bandera y el cambio se hace al salir de la interrupción |
| Aserciones | si falla `configASSERT`, se desactivan las interrupciones, el número de línea se escribe en `freertosAssertLine` y todo se detiene; puede leerse con un comando de depuración |

## 4. Tareas y prioridades

En FreeRTOS, un número más alto significa mayor prioridad. En el uC/OS original ocurría lo contrario: los números más bajos tenían más prioridad; la tarea principal y la de tonos eran 1 y la tarea HR_C7000 era 3.

| Tarea | Prioridad | Equivalente original | Despertar (objetivo) |
|---|---|---|---|
| rf (conmutación de RF) | 7 | antes estaba en la interrupción de HR_C7000 | abrir y cerrar PA y LNA en cada ráfaga durante la transmisión DMR (sincronización más ajustada) |
| cable_link (cable de programación) | 6 | `tick_com_request()` | la interrupción de UART0 notifica cada byte; las peticiones de depuración se responden aunque otra tarea no ceda el procesador |
| hrc7000 (DMR) | 5 | `hrc7000TaskFunction`, antes sondeaba cada 1 ms | el trabajo de las ranuras temporales no puede esperar; solo se ejecuta en modo DMR |
| radio (recepción/transmisión) | 4 | trx.c, el detector de squelch del bucle principal | squelch, señal y VOX cada 25 ms; las peticiones de la interfaz envían notificaciones |
| hotspot (hotspot) | 4 | hotspot.c, antes en el bucle principal de la UI | ejecuta la máquina de estados cada 1 ms mientras el hotspot está activo; se notifica al llegar tramas del cable de programación o tramas de RF |
| input (entrada) | 3 | escaneo de teclado del bucle principal | escanear el teclado cada 10 ms; comprobar batería, hora y apagado automático cada segundo; baliza APRS |
| sound (tonos) | 3 | `soundBeepTaskFunction`, antes sondeaba cada 1 ms | notificar cuando haya un tono que reproducir; avanzar por el tick durante la reproducción |
| ui (interfaz) | 2 | `applicationMainTask` | bloqueada en la cola de eventos, véase [ui-design.es.md](ui-design.es.md) sección 6 |
| gps | 1 | gps.c | notificar cuando UART1 recibe NMEA |
| idle | 0 | tarea inactiva de uC/OS | proporcionada por el núcleo, se ejecuta en RAM |

Notas:
- El tratamiento de las ranuras temporales DMR y la conmutación de RF tienen requisitos temporales estrictos, por eso tienen la prioridad más alta. En el sistema original su prioridad era menor que la de la tarea principal y recurrían al sondeo cada 1 ms para cumplir los plazos.
- Siguiendo el principio de «usar notificaciones por evento siempre que sea posible», el sondeo de cada tarea se sustituye gradualmente por notificaciones de tarea enviadas desde interrupciones. La primera versión mantiene los ritmos de sondeo originales (1 ms / 10 ms); cuando la funcionalidad esté completa se cambiarán una a una.

## 5. Interrupciones

| Interrupción | Vector | Tratamiento | Regla |
|---|---|---|---|
| TIMER0 | 33 | tick de FreeRTOS | solo avanzar el tick |
| TIMER2 | 34 | contador de 1 ms `uwTick`, contador de segundos, rueda, detección de bloqueo | sin operaciones bloqueantes; la detección de bloqueo responde aquí a las peticiones del cable de programación |
| TIMER3 | 35 | ADC de batería | |
| UART0 | 44 | cable de programación (CPS / comandos de depuración; tramas MMDVM del hotspot) | notificar a la tarea cable_link con cada byte recibido; la tarea decide si la petición está completa; las tramas MMDVM que empiezan por 0xE0 se ensamblan en la interrupción y se entregan a la tarea hotspot (cuando el tipo de hotspot está activado) |
| UART1 | 42 | GPS | |
| GPIOB | 46 | rueda | |
| Lectura / escritura PCM | 59 / 60 | muestreo de audio (captura del micrófono, reproducción) | debe ser rápido, en RAM |
| HR_C7000 sistema / recepción de ranura / transmisión de ranura / ráfaga de transmisión | 61 / 63 / 62 / 64 | DMR | **no se puede esperar `ticksGetMillis()` dentro** (la interrupción del tick no puede interrumpirlas, se bloquearía); el vector 64 queda fuera de las primeras 32 interrupciones y requiere el segundo banco de registros del PIC (`PIC_MASK_1`) |

Todas las funciones de tratamiento de interrupciones **no activan las interrupciones** y no se anidan. Aunque la capa de portabilidad tolera el anidamiento, el diseño no depende de él.

## 6. Distribución de la memoria

| Zona | Dirección | Contenido |
|---|---|---|
| Zona de aplicación en Flash | desde 0x0300C000, 0xD2000 bytes | el cargador de arranque de Baofeng está en 0x1000~0xBFFF; la imagen de aplicación lleva una cabecera BFUV32-V2 de 256 bytes |
| Caché Flash | 8 MB desde 0x03000000 | caché de escritura diferida de 4 vías, activada por crt0 |
| RAM | 0x00010000~0x00058000 | segmentos de datos, código en RAM (tabla de vectores, núcleo, capa de portabilidad, `.staticcode`), bss (pilas de tareas) y pila de interrupciones de 4 KB |
| Pila de arranque | 0x00057FFC hacia abajo 4 KB | solo se usa en `main()` antes de iniciar el planificador |
| Zona de códec / actualización | 0x00044400 ~ 0x00056F24 (74.8 KB, `__update_area_start/end` de `ckcpu.ld`) | nuestro códec (`.vocoder_overlay`); `vocoder_sync()` lo copia de Flash la primera vez que se codifica o decodifica DMR; no se admite el códec de fábrica. El códec ocupa 53.4 KB: código del codificador (en RAM para evitar que el bus Flash interfiera con el micrófono), las tablas usadas con frecuencia (`AMBE_RAM_DATA`, `.vocoder_rodata`) y el estado de codificación/decodificación; el código del decodificador permanece en Flash con caché, lo cual es más rápido |
| Programa de actualización | 0x00044400 | durante una actualización por cable de datos, el cargador del firmware lo coloca aquí y lo ejecuta (véase la sección 8); en ese momento la recepción/transmisión está detenida |

La RAM ya está muy justa (el bss del firmware original era de unos 145 KB). El tamaño de las pilas de las tareas debe fijarse según la marca de agua alta medida (`uxTaskGetStackHighWaterMark`). Entre g_top_irqstack y 0x44400 hay espacio libre; la herramienta de depuración del cable de programación (trampolín, pila grande) lo usa: en la versión del 2026-11-18 ocupa unos 29.8 KB. Las rutinas de registro y prueba de depuración (nivel del micrófono, monitor / captura / registro de transmisión / prueba de transmisión de P25, captura de discriminador de NXDN, seguimiento de transmisión DMR, medición de velocidad del códec; unos 26 KB) solo se conservan completas con `make DEBUG=1`; en la versión de lanzamiento queda solo 1 registro y las funciones de prueba no se enlazan; las herramientas correspondientes en `tools/debug` requieren la versión de depuración.

**¿Código en RAM o en Flash?** (medida del 2026-11-06): la RAM tiene un solo puerto y la búsqueda de instrucciones debe esperar a los accesos a datos, por lo que los bucles pequeños son más rápidos en Flash con caché (decodificador: 2.13 ms frente a 2.48 ms); en cambio, las tablas grandes de acceso aleatorio son muy lentas en Flash (la caché no las puede contener) y deben ir en RAM. La excepción es el código del codificador DMR: en Flash, la calidad de la voz transmitida empeora; la actividad del bus Flash se filtra en el micrófono.

## 7. Restricciones de diseño que deben conservarse

Son lecciones obtenidas experimentalmente en el firmware original; la nueva arquitectura debe respetarlas:

1. **El audio FM no pasa por la banda base de HR_C7000, como en el equipo original**: al recibir, la conmutación de audio 0x2F (en la tabla de pines, «Switch audio PWM/FD6818») se pone en alto y el altavoz se conecta directamente a la salida de audio de FD6818; al transmitir solo se usa el canal de micrófono propio de FD6818 y la banda base no activa la transmisión FM (FM_PTT = 0). Si el audio pasa por la banda base (ADC y DAC del codec), se oyen la actividad del bus de la CPU, la Flash y el LCD, además de las interferencias del módulo GPS: en el firmware original, todos los problemas de «se oye la actividad del bus» tenían esta causa (2026-11-04, se encontró parcheando el firmware de fábrica para leer sus registros durante la recepción/transmisión). Siguiendo la ruta de fábrica ya no hace falta meter código en RAM para reducir el ruido, limitar la actualización de la pantalla ni fijar las líneas de datos del LCD durante la transmisión; todo eso se retiró y se comprobó por escucha, caso por caso.
2. **Al transmitir DMR, cuidado con DB6/DB7 del LCD**: las esferas de soldadura de estas dos líneas están junto a la entrada del micrófono del codec (A12/B12). El micrófono DMR pasa por el codec y el firmware original oyó sus conmutaciones como chasquidos durante la transmisión FM (entonces FM también pasaba mal por el codec). En las pruebas de transmisión DMR, si hace falta, recupera de la historia de git la forma de fijar estas dos líneas (`fb_hold_data_lines_begin/end` anteriores a 6a855ea).
3. **Lo que se envía a la pantalla lo decide únicamente el framebuffer**: la interfaz se redibuja por completo en cada ocasión y el framebuffer compara qué ha cambiado para enviarlo; el código de la interfaz no registra «qué hay que redibujar».
4. **No esperar al tick dentro de las interrupciones de HR_C7000**.
5. **Las peticiones en el cable de programación bloquean el PTT durante 1 s** (`cpsLinkBusy`): los bytes del cable se pueden interpretar erróneamente como el PTT del conector de auriculares. Durante la depuración no sondees de forma continua.
6. **FD6818 en DMR: registro 0x43 = 0x4048**, volumen de recepción con el valor de calibración de fábrica, etc.; véanse los comentarios y el historial de confirmaciones en `firmware/dh4570_IAP`.
7. **Si hay dudas, compara los registros con el firmware de fábrica**: puede restablecerse desde una copia de seguridad; puede parchearse para guardar los registros en la flash de datos durante la recepción/transmisión y después leerlos con este firmware para comparar.

3. **La decodificación DMR no se puede hacer con las interrupciones desactivadas**: 3 tramas por ráfaga tardan 7 ~ 15 ms y la interrupción de reproducción pide un bloque cada 10 ms; decodificar con las interrupciones cortadas corta el flujo de reproducción (huecos de 60 ms y chasquidos). `hr_c7000.c` solo copia 27 bytes dentro de la sección crítica y decodifica fuera de ella.
4. **Conectar el micrófono según el modo, no conmutarlo en cada transmisión**: MIC_MUT en alto conecta FD6818 (FM), en bajo conecta el codec del módem (DMR); se configura según el modo del canal en `radio.c apply_channel()`, como en el equipo original. Conmutarlo en cada transmisión deja en la captura un impulso que llega a −32000 y se emite como un golpe al inicio.
5. **Descartar la captura al inicio de la transmisión DMR y reiniciar el codificador**: al abrir la captura (bit 4 de AUDIO_CONTROL), el ADC baja de unos 12000 al valor de continua del micrófono (unos 2470) en 150 ms. Esa parte se capta al enviar la cabecera; `DMR_STATE_TX_START_4` descarta los datos acumulados y, a la vez, llama a `codecInit()` para reiniciar el codificador; de lo contrario, el codificador habrá visto esa parte, emitirá un «pum» y clasificará la voz posterior como baja. Al arrancar, `dmr_sound_init()` desactiva los bits 4 y 5 de AUDIO_CONTROL (no se limpian solos tras un reinicio).

### Historial: artículos 1 y 2 sustituidos (definidos el 2026-11-03, modificados el 2026-11-04)

Las dos reglas originales eran las siguientes y se conservan como registro. Los fenómenos medidos entonces eran reales (no se oía nada con la RAM en vano, leves tic-tac al leer Flash, tic-tac fuertes al leer registros de periféricos, chasquidos al escribir en el LCD y se oían por separado las conmutaciones de DB6/DB7), pero la conclusión era errónea: esos sonidos se oían porque el audio FM pasaba por la banda base de HR_C7000. Una vez enrutado el audio como en el equipo original, estas medidas se retiraron una a una y se verificaron por escucha: ninguna era necesaria.

> 1. **No acceder a Flash ni a periféricos durante la recepción FM**: se oye la actividad del bus. Todo código que se ejecute mientras el squelch de recepción FM está abierto, incluidas la tarea inactiva, los bucles de espera y la lectura del RSSI por SPI por software, debe estar en RAM. El núcleo ya está en RAM.
> 2. **DB6/DB7 no deben conmutar durante la transmisión FM**: las esferas de soldadura de las líneas de datos DB6/DB7 del LCD están junto a la entrada del micrófono del codec (A12/B12). Durante la transmisión hay que fijar estas dos líneas como GPIO a nivel bajo y actualizar solo el temporizador y la barra de nivel del micrófono en la ventana predefinida (`lcdHoldDataLinesBegin/End` del firmware original).

## 8. Herramientas de depuración

- Excepciones: crt0 escribe el número de excepción, EPC, EPSR y LR en `dm32Exception[]` y se detiene.
- Aserciones: `freertosAssertLine`.
- Comandos de depuración por cable de programación (`dm32dbg.py`): lectura y escritura de memoria, llamada a funciones; tras portarlos son el principal medio para investigar problemas.
- Detección de bloqueo: si el bucle principal no se ejecuta durante más de 2 segundos, la interrupción de TIMER2 registra el PC interrumpido y responde en lugar del cable de programación.
- **Perro guardián** (`services/systime.c`): se activa al terminar el arranque (timeout de 3 s) y la interrupción de 1 ms lo alimenta mientras el tick y la tarea principal estén funcionando. Tras 5 s de bloqueo se deja de alimentarlo y se reinicia en unos 8 s; si se detienen todas las interrupciones o hay una excepción de CPU (interrupciones desactivadas), se reinicia a los 3 s. Se sigue alimentando con normalidad mientras el cable de programación esté en uso (petición en los últimos 10 s, `dm32dbg.py` leyendo el estado de bloqueo) o cuando `systime_watchdog_hold` sea distinto de 0. Se desactiva al apagar (`power_off()`, apagado automático con la rueda aún activa y la alimentación sin cortar) y antes de la actualización por cable de datos. Antes del reinicio se escribe el motivo en RAM no volátil (registro de reinicio del segmento `.noinit`); tras el reinicio, `systime_last_reset` ([0] número mágico, [1] motivo: bit 0 tick detenido / bit 1 tarea principal detenida, o 0x100 + número de excepción, [2] PC; el resto, igual que `systime_monitor_last` o PSR y LR de la excepción) y `systime_watchdog_resets` (número de reinicios por perro guardián desde el encendido) se leen con `dm32dbg.py`. Los registros del perro guardián se conservan tras el reinicio provocado por él: si después de un reinicio por bloqueo se quiere entrar en modo de actualización con PTT+SK1, es más seguro apagar y volver a encender (no se ha confirmado si el cargador de arranque desactiva el perro guardián).
- **Actualización por cable de datos** (sin entrar en modo de actualización): `python tools/debug/fw_update.py`. El cargador incluido en el firmware (`services/serial_update.c`, comandos de depuración 'D' 'U' "UPD!") detiene primero la recepción/transmisión, bloquea todas las operaciones y desactiva las interrupciones; después coloca en 0x44400 el programa de actualización enviado por el ordenador (`tools/debug/updater/updater.bin`, incluido en git; recompilar con `build.sh` tras modificar `updater.c`) y lo ejecuta. Compara CRC por sectores de 4 KB, escribe solo los sectores cambiados, verifica leyendo de vuelta y, al final, reinicia con el perro guardián. Velocidad 250000 (a 375000, los bytes enviados por la radio al ordenador se pierden de vez en cuando; la radio verde se interrumpió a mitad de una actualización). Reescribirlo todo tarda unos 33 s. Solo escribe firmware con la marca del cargador; no toca el cargador de arranque (por debajo de 0xC000), así que PTT+SK1 sigue funcionando si falla.
- **Reinicio**: solo el perro guardián puede reiniciar el chip completo (como al encender: el módem y el codec vuelven al estado de reset; la RAM se conserva). El contador del perro guardián cuenta desde el valor inicial hasta el desbordamiento (`WDG_OT_LOAD` 7:C0000000, unos 60 s), sus registros solo se pueden escribir en palabras de 32 bits y se conservan tras un reinicio provocado por él: lo primero que hace `clock_init()` en el firmware es desactivarlo, o se reiniciaría en bucle. `watchdog_reset()` (`hal/watchdog.c`) reinicia en unos 1 s; se usa para el reinicio tras la programación. `SYS_SOFT_RSTN = 0` se bloquea (los ajustes del reloj y de la interfaz Flash no se reinician); saltar a la entrada del cargador de arranque (0x03001000) arranca, pero los periféricos conservan su estado (lo que provocó que, tras un reinicio, la transmisión DMR no tuviera audio).
- Lectura y escritura de RAM por cable de programación para probar el códec: `vocoder/py/vocoder_bench.py time` (velocidad y tiempo de cada paso), llamada directa a `vocoderEncodeFrame` / `vocoderDecodeFrame` y comparación bit a bit con la versión en C del ordenador (véase `vocoder/README.md`). Antes de escribir un programa de prueba en 0x44400, comprueba que la radio esté libre (`slotState` vale 0); si no, se sobrescribirá el decodificador en ejecución.
