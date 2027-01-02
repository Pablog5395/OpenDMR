# Manual de usuario de Peperina (OpenDMR) — Español

Guía práctica para el **Baofeng DM-32 / DM-32UV** con el firmware **Peperina 0.12.9 r6** (base OpenDMR v0.12.9 / `origin/develop`, sin wideband 16–108 MHz; incluye APRS, satélites, YSF/WIRES-X, Tetris y mejoras propias).

Todas las capturas de este manual son reales, tomadas de la pantalla de la radio (240×320) con `tools/debug/fshot.py` por el cable de programación. La interfaz está en español y corresponde a la configuración actual del equipo.

> **Antes de flashear o modificar nada**: guardá una copia de los dos chips de flash (ver la guía de instalación). La copia contiene la calibración propia de tu radio.

## Contenido

1. [Teclas y atajos](#1-teclas-y-atajos)
2. [La pantalla y los menús](#2-la-pantalla-y-los-menús)
3. [Modo canal](#3-modo-canal)
4. [Modo VFO y modos de emisión](#4-modo-vfo-y-modos-de-emisión)
5. [Recepción y llamadas](#5-recepción-y-llamadas)
6. [Transmisión](#6-transmisión)
7. [Exploración (scan) y bloqueos](#7-exploración-scan-y-bloqueos)
8. [Doble escucha (dual watch)](#8-doble-escucha-dual-watch)
9. [Contactos y destinos de llamada](#9-contactos-y-destinos-de-llamada)
10. [Menú principal](#10-menú-principal)
11. [Copia de frecuencia](#11-copia-de-frecuencia)
12. [Opciones](#12-opciones)
13. [APRS](#13-aprs)
14. [Satélites](#14-satélites)
15. [YSF y WIRES-X](#15-ysf-y-wires-x)
16. [Bloqueo, teclas rápidas y ajustes de teclas](#16-bloqueo-teclas-rápidas-y-ajustes-de-teclas)
17. [CPS, hotspot y actualización de firmware](#17-cps-hotspot-y-actualización-de-firmware)
18. [Límites actuales](#18-límites-actuales)

---

## 1. Teclas y atajos

| Tecla | Qué hace |
|---|---|
| **Tecla de menú** (izquierda, bajo la pantalla) | Menú / OK. En las pantallas principales, una **pulsación corta abre el menú principal** y una **pulsación larga abre la edición** del canal o VFO |
| **Tecla de retorno** (derecha, bajo la pantalla) | Atrás / borrar un dígito. **Pulsación larga: ir al inicio.** En canal pasa al VFO; en el VFO vuelve al canal |
| ▲ ▼ | Canal (modo canal), frecuencia (VFO), moverse en listas |
| ◀ ▶ | Cambiar el valor de la fila seleccionada; en las pantallas principales, grupo de llamada (DMR/P25/NXDN) o squelch (FM) |
| Perilla | Igual que ▲ ▼ |
| SK1, SK2 (laterales) | Solas tienen su función; mantenidas con otra tecla forman combinaciones |
| PTT | Transmitir |
| Dígitos, `*`, `#` | Números de canal, frecuencias, números; atajos en las pantallas principales |

La barra inferior indica qué hacen las teclas en cada pantalla. En las listas: `≡` selecciona/abre, las flechas mueven y la perilla cambia el valor.

### Atajos por defecto en las pantallas principales

| Teclas | DMR / digitales | FM / analógicas |
|---|---|---|
| `#` | Entrar grupo de llamada / llamada privada (YSF: DG-ID; segunda pulsación: DTMF; siguiente: WIRES-X) | Entrar tono DTMF |
| `SK2 + #` | Lista de contactos | Lista de contactos DTMF |
| `#` largo | Invertir repetidor (solo canal) | Igual |
| `*` | Timeslot | Ancho de banda 12,5 / 25 kHz |
| `*` largo | Volver al timeslot propio del canal | — |
| `SK1 + *` | Cambiar modo: FM → AM → USB → LSB → DMR → P25 → NXDN → M17 → YSF → D-STAR | Igual |
| `▶` / `◀` | Subir/bajar grupo de llamada | Squelch + / − |
| `SK2 + ▶ / ◀` | Potencia + / − | Igual |
| `SK2 + ▶` largo | Potencia de usuario | Igual |
| `SK2 + ▲ / ▼` | Zona + / − (canal); en VFO cambia Rx o Tx | Igual |
| `SK2` solo | Volver a llamar al último grupo | — |
| `SK1` solo | Radio FM de difusión (con teclado bloqueado sin PIN: To VFO en el canal actual; de nuevo: vuelve al canal) | Igual |
| `SK1 + #` | Bloquear teclado; de nuevo mientras está bloqueado: desbloquear | Igual |
| `SK1 + ▶` | Luz de fondo sí/no (modo Manual) | Igual |
| `SK2 + atrás` | Dual watch on; de nuevo: off (ver [8](#8-doble-escucha-dual-watch)) | Igual |
| `SK1 + ▲ / ▼` | Scan ascendente / descendente | Igual |
| `SK1 + 1` | APRS on/off | Igual |
| `SK1 + 3` | Enviar baliza APRS ahora | Igual |
| `SK1 + 4` | Copia de frecuencia | Igual |

Todos estos atajos se pueden cambiar en **Opciones → Opc. teclas** (ver sección 16).

**Lista TG** (sin teclas por defecto: se asigna en Opc. teclas). En un canal o VFO DMR, P25 o NXDN muestra las listas TG del codeplug, `Ninguna` primero, desde la que está en uso; la tecla izquierda elige una. En un canal es para ahora, como los demás cambios con teclas; en un VFO se conserva. Un grupo o timeslot elegido antes da paso al contacto propio del canal o VFO. En otros modos muestra el aviso «Solo DMR, P25, NXDN».

---

## 2. La pantalla y los menús

<img src="manual/es/channel-aprs.png" alt="Pantalla de canal"> <img src="manual/es/main-menu.png" alt="Menú principal">

- **Barra de estado** (arriba): hora y mensajes sin leer a la izquierda; iconos de scan, bloqueo de teclado, GPS y batería con porcentaje a la derecha. Toda la barra se pone verde al recibir y roja al transmitir.
- **Área principal**: en las pantallas de canal/VFO, tarjetas modernas con el nombre del canal, frecuencia RX (borde verde) y frecuencia TX (borde rojo), etiquetas de modo/tono/squelch y medidor S.
- **Barra inferior**: en las pantallas principales muestra modo, potencia y ancho de banda o código de color; en listas muestra las funciones de las teclas.
- **Listas**: barra de título con nombre y posición (`1/14`), filas con iconos, fila seleccionada resaltada. Las opciones de sí/no son interruptores; los porcentajes tienen una barra; el valor que se cambia aparece entre `‹ ›`. **Los cambios se aplican y guardan al instante**: no hay OK/Cancelar. Se muestran 7 filas por página y ▲ ▼ dan la vuelta al llegar a los extremos.

Los colores tienen significado: verde = recepción, rojo = transmisión, color de acento = seleccionado, ámbar = aviso (batería baja, scan, timeout próximo). Los colores dependen del tema.

---

## 3. Modo canal

<img src="manual/es/channel-aprs.png" alt="Canal APRS"> <img src="manual/es/channel-dmr.png" alt="Canal DMR"> <img src="manual/es/channel-ysf.png" alt="Canal YSF">

La radio arranca en modo canal (o en VFO si se dejó allí). En la tarjeta principal se ven la zona/posición, el nombre del canal, RX, TX, el medidor S y el modo con su código (DMR: timeslot y color code).

En los canales **FM**, debajo de los chips se muestra centrada y resaltada la posición GPS propia en grados, minutos y segundos (p. ej. `34°36'13"S 58°22'54"W`), refrescada una vez por segundo. Si el GPS está encendido pero aún no hay fix muestra `GPS --`; apagado muestra `GPS No`. Se oculta con **Opciones → Opc. pantalla → `GPS en FM`** (Sí por defecto).

El último TG/PC elegido en un canal (con `#`, contactos o ◀▶) se guarda en flash y se restaura al encender si volvés a ese canal y zona; cambiar de canal lo olvida como antes.

| Para | Teclas |
|---|---|
| Cambiar de canal | ▲ ▼ o la perilla |
| Ir al canal N de la zona | Escribir el número y pulsar la tecla de menú (retorno cancela) |
| Cambiar de zona | `SK2 + ▲ ▼` o Menú → Zona |
| Grupo de llamada / squelch | ▶ ◀ |
| Potencia | `SK2 + ▶ ◀` |
| Timeslot / ancho de banda | `*` |
| Ir al VFO | Tecla de retorno (corta) |
| Menú principal | Tecla de menú (corta) |
| Editar este canal | Mantener tecla de menú |
| Detalles del canal | `SK2 +` tecla de menú |

### Edición del canal (mantener la tecla de menú)

<img src="manual/es/channel-edit.png" alt="Edición del canal"> <img src="manual/es/channel-edit-2.png" alt="Edición del canal, más opciones"> <img src="manual/es/channel-value.png" alt="Página de valor">

Las pantallas principales muestran solo el canal; **mantener la tecla de menú** abre una grilla con el nombre del canal (con etiqueta «Edit»), fila para RX y TX, y luego los ajustes en mosaicos (3 por fila). Los triángulos ▲▼ indican que hay más mosaicos arriba/abajo.

- **Flechas**: moverse entre mosaicos; ◀ ▶ avanza de a uno (con vuelta), ▲ ▼ sube/baja por columna.
- **Perilla**: cambia el valor del mosaico seleccionado **al instante**; se guarda al salir o al apagar. No hay OK/Cancelar.
- **Tecla de menú**: abre la **página de valor** del mosaico (valor grande y valores anterior/siguiente; la perilla o ◀ ▶ cambian; menú confirma y vuelve; retorno restaura y vuelve). En mosaicos con `›` ejecuta la acción.
- **Tecla de retorno**: vuelve; mantenida: inicio.
- Frecuencias: la perilla sobre RX la sintoniza (TX se desplaza con el mismo offset); sobre TX elige el siguiente shift de repetidor; los dígitos (o menú) permiten escribir la frecuencia (se fija a los 8 dígitos o con menú; ◀ borra; retorno cancela).
- Mosaicos: potencia, modo, squelch, ancho de banda, Tono, Tono(TX), timeslot, código color, contacto, lista TG… y luego: Dual, Dual fijo, Filter, DMR filt, CC Scan, TS Filter, Lockout, Direct, Dist sort, Add zone `›`, To VFO `›`, Write ch `›`, Details `›`.
- **Details `›`** abre la pantalla completa de detalles del canal.

### Detalles del canal

<img src="manual/es/channel-details.png" alt="Detalles del canal 1"> <img src="manual/es/channel-details-2.png" alt="Detalles del canal 2"> <img src="manual/es/channel-details-3.png" alt="Detalles del canal 3"> <img src="manual/es/channel-details-4.png" alt="Detalles del canal 4"> <img src="manual/es/channel-details-5.png" alt="Detalles del canal 5">

Nombre, frecuencias RX/TX, modo, ID DMR, código color (NAC en P25, RAN en NXDN, CAN en M17, DG-ID en YSF), timeslot, lista TG, contacto, CTCSS/DCS RX y TX, ancho de banda, paso, timeout TX, solo RX, trunking P25, tasa (NXDN48/NXDN96; YSF: DN/VW), salto de zona, saltar todo, VOX, potencia, squelch, aviso, eco, TA Tx TS1/TS2 (talker alias), configuración APRS, ruta APRS (p. ej. `WIDE1-1,WIDE2-1`) y `Forzar DMO`.

- ▲ ▼ elige una fila; ◀ ▶ o la perilla cambian el valor.
- Frecuencias e ID DMR se escriben con dígitos (8 dígitos, ◀ borra).
- Lista TG, contacto y configuración APRS se eligen por nombre.
- **Los cambios se aplican y guardan al instante** en el codeplug al salir; no hay OK/Cancelar.

---

## 4. Modo VFO y modos de emisión

La tecla de retorno en la pantalla de canal pasa al VFO; de nuevo vuelve al canal. Hay dos VFO (A y B): **mantener retorno** cambia entre ellos.

<img src="manual/es/vfo-idle.png" alt="VFO"> <img src="manual/es/freq-entry.png" alt="Ingreso de frecuencia">

| Para | Teclas |
|---|---|
| Cambiar la frecuencia elegida | ▲ ▼ o la perilla (un paso) |
| Elegir frecuencia RX o TX | `SK2 + ▲` (RX) / `SK2 + ▼` (TX) |
| Escribir frecuencia | Dígitos (p. ej. `43500000`; se fija a los 8 dígitos o con menú; retorno borra) |
| Intercambiar RX/TX manteniendo | `SK1 + SK2` |
| Cambiar modo | `SK1 + *` |
| Squelch / grupo de llamada | ▶ ◀ |

Ambas frecuencias se muestran en tarjetas (RX borde verde, TX borde rojo; los dos últimos dígitos en tamaño pequeño). La frecuencia activa se muestra en blanco con un `^` del color correspondiente debajo de los dígitos que cambia el paso.

### Edición del VFO (mantener la tecla de menú)

<img src="manual/es/vfo-edit.png" alt="Edición del VFO"> <img src="manual/es/vfo-edit-2.png" alt="Edición del VFO, más mosaicos">

Igual que la edición del canal, con mosaicos propios: **Tone scan `›`** (busca el tono que usa la otra estación; solo FM), **Scan lo `›` / Scan hi `›`** (límites de scan del VFO), **Tx ↔ Rx `›`**, **Rx → Tx `›` / Tx → Rx `›`**, **New chan `›`** (guardar el VFO como canal nuevo) y **Details `›`**.

### Cada modo en pantalla

**FM / Analógicos**

<img src="manual/es/vfo-idle.png" alt="VFO FM"> <img src="manual/es/vfo-am.png" alt="VFO AM"> <img src="manual/es/vfo-usb.png" alt="VFO USB"> <img src="manual/es/vfo-lsb.png" alt="VFO LSB">

- **AM, USB y LSB son solo recepción** (el chip RF solo transmite FM): la barra inferior muestra `Solo RX`. AM usa el squelch por ruido; USB/LSB por nivel de señal (0 % siempre abierto). El paso de USB/LSB tiene opciones propias (0,1 / 0,5 / 1 / 2,5 / 5 / 6,25 / 9 / 10 kHz). Sintonizá la portadora suprimida (p. ej. 144.300 MHz) y ajustá apenas hasta que la voz suene clara.
- **108–137 MHz (aeronáutico) es solo recepción**: poné AM con `SK1 + *`. El PTT muestra `FUERA DE BANDA`.
- **RX extendida** (Opciones → Opc. radio → `Extended RX`, apagada por defecto) habilita bandas de recepción adicionales (16–65, 180–200 y 520–740 MHz; nunca transmiten).

**DMR**

<img src="manual/es/channel-dmr.png" alt="Canal DMR"> <img src="manual/es/vfo-dmr.png" alt="VFO DMR">

La barra inferior muestra `DMR`, potencia y ancho de banda, y a la derecha `TS1/TS2 CCx`. El timeslot se cambia con `*`; el color code (0–15) se ajusta en los detalles del canal (en un VFO se comporta como canal). Grupos de llamada con ▶ ◀, `#` o contactos.

**P25**

<img src="manual/es/vfo-p25.png" alt="VFO P25">

P25 Phase 1 convencional (simplex, llamadas de grupo, claras). Debajo de la frecuencia aparece el grupo y a la derecha el NAC (p. ej. `NAC 293`). El **NAC** (12 bits en hexadecimal, 293 por defecto) filtra como el color code; `F7E` recibe todos y muestra el NAC escuchado. Se edita en los detalles del canal o se escribe con dígitos (`2`/`3` repetidas dan A–F). **Trunking P25** (solo recepción): activar `Trunking` en los detalles; la radio lee el canal de control y sigue las concesiones de voz. **P25 VC hang** en Opc. radio ajusta cuánto permanece en el canal de voz tras una llamada. Con una lista TG pero sin contacto (y sin grupo elegido), la línea TG muestra el nombre de la lista y TG None, también en dual watch: se sigue la lista y el canal nunca transmite (así en todo canal de solo recepción). `*` durante una llamada seguida bloquea ese grupo (corto: hasta apagar; largo: permanente). El bloqueo de grupo se lista en Bloqueos scan.

**NXDN**

<img src="manual/es/vfo-nxdn.png" alt="VFO NXDN">

NXDN48 simplex (6,25 kHz) y NXDN96 (12,5 kHz) en claro; ambos se reciben y se transmiten (NXDN96 con voz EHR y un frame FACCH1 con la llamada por cada frame de voz, como las radios Kenwood e Icom; EFR no se decodifica ni se transmite). La barra muestra `NXDN` y el ancho. El **RAN** (0–63, por defecto 1; 0 recibe todo) se edita en detalles del canal (fila que reemplaza al color code). La fila **Rate** elige NXDN48/NXDN96. El destino (grupo o contacto individual) se elige con ▶ ◀, `#` o contactos. Tu **ID NXDN** se configura en Opc. generales → `ID NXDN` (si no, se usa el ID DMR). El llamante se muestra por un contacto privado con ese número o por la base de IDs (lista NXDN de RadioID, ver sección 17); si no, por su ID.

**M17**

<img src="manual/es/vfo-m17.png" alt="VFO M17">

M17 4FSK 12,5 kHz, voz Codec 2 3200, simplex. La barra muestra `M17` y `12.5K`; debajo de la frecuencia aparece `ALL` con el **CAN** (0–15). El CAN se ajusta en los detalles del canal (fila del color code). Transmite siempre a ALL desde el indicativo configurado en el CPS.

**YSF**

<img src="manual/es/channel-ysf.png" alt="Canal YSF"> <img src="manual/es/vfo-ysf.png" alt="VFO YSF">

Yaesu System Fusion (C4FM, 12,5 kHz, voz simplex DN (AMBE+2) o VW (IMBE)). La barra muestra `YSF` y `12.5K`; debajo aparece `All` y el **DG-ID** (0–99). El DG-ID se edita en los detalles del canal (fila del color code) y con `#` en la pantalla principal. La fila **Rate** (tasa) de los detalles del canal o VFO elige **DN** o **VW** (◀ DN, ▶ VW): solo decide lo que se transmite; VW tiene mejor sonido pero no lleva GPS ni datos. Un canal YSF nuevo es DN. Transmite a ALL desde el indicativo del CPS. Recibe DN, V/D modo 1 y VW; una llamada VW muestra `VW` en la pantalla de llamada. Los llamados DN con GPS muestran distancia/dirección y pueden incluir tu posición si `YSF` está activo en Opc. APRS y APRS está encendido.

**D-STAR**

<img src="manual/es/vfo-dstar.png" alt="VFO D-STAR">

D-STAR (GMSK 4800, 12,5 kHz, AMBE 3600x2400), simplex o vía repetidor/hotspot. La barra muestra `D-STAR` y `12.5K`; debajo `All`. El indicativo se configura en el CPS. En los detalles del canal la fila **RPT** elige `DIRECT` o el repetidor/hotspot configurado (RPT1 = indicativo + módulo; RPT2 = indicativo + G). Recibe voz y mensaje de 20 caracteres; no GPS/D-PRS ni datos rápidos. El PTT transmite en la frecuencia corregida por Doppler solo si el indicativo está configurado.

---

## 5. Recepción y llamadas

<img src="manual/es/vfo-idle.png" alt="Recepción">

- Al recibir, toda la barra de estado se pone **verde** y el medidor S se ilumina. Escala: S1 = −121 dBm, 6 dB por unidad, S9 = −73 dBm; sobre S9 se muestra el exceso en rojo (`+xxdB`).
- **DMR**: panel del llamante con indicativo (o ID), nombre/ciudad/país desde la base de IDs DMR, posición si la llamada trae GPS (distancia y dirección o coordenadas), frecuencias RX/TX, grupo de llamada o destinatario y tiempo de llamada. Los nombres salen de contactos, base de IDs o talker alias.
- Las llamadas se guardan en **Últ. escuchado**. `SK2` devuelve la llamada al grupo recién escuchado (o al llamante si fue privada).
- En canales DMR y P25, la pantalla de canal muestra los **últimos dos llamantes** de ese protocolo (se apaga con Opc. pantalla → `Últ. llamadas`).
- **FM**: audio cuando abre el squelch; ▶ ◀ cambia el squelch y se muestra un momento. 0 % está siempre abierto; un tono RX sigue aplicándose. En el canal FM también se muestra la posición GPS propia (ver sección 3).
- **FM, MDC1200**: el ID de unidad de un paquete MDC1200 (p. ej. un PTT ID) se muestra como tarjeta de llamante: el ID en 4 dígitos hexadecimales en grande (o el nombre de un contacto privado con ese número, con el ID debajo), `MDC1200` debajo, y `EMERG` en la barra de estado si es emergencia. La tarjeta queda mientras hay portadora y 5 s después, y la entrada va a **Últ. escuchado**. Se decodifica también con el squelch cerrado.
- **APRS**: al recibir una baliza en un canal APRS analógico se abre la pantalla de la estación escuchada (ver sección 13).

---

## 6. Transmisión

Mantené **PTT** para transmitir y soltalo para terminar. La pantalla de transmisión muestra la barra en rojo, el destino (`Llamada grupo` / zona-canal), frecuencia, temporizador grande y medidor de micrófono de 8 segmentos. Si no se puede transmitir (fuera de banda, solo RX, timeout, repetidor sin respuesta o sin indicativo en M17/YSF/D-STAR) el motivo queda visible hasta soltar PTT. En **DMR vía repetidor** el temporizador y el timeout no cuentan mientras se despierta el repetidor (`Despertar rep.`): arrancan recién cuando el repetidor responde y la voz sale al aire.

- **FM**: `SK2` envía el tono de repetidor de 1750 Hz; los dígitos envían DTMF. Debajo del temporizador se muestra centrada la **posición GPS propia** en grados/minutos/segundos (con letra adaptativa) para poder leerla en voz; respeta **Opciones → Opc. pantalla → `GPS en FM`** (si no hay fix muestra `GPS --` o `GPS No`).
- Tono de inicio/fin, MDC1200 y eliminación de cola: **Opciones → Opc. sonido → Tonos TX FM**.
- **VOX**: Opc. sonido → `Umbral VOX` (0 = apagado) y `Cola VOX`.
- **PTT fijo** (Opc. radio): una pulsación mantiene la transmisión y otra la corta; requiere que el canal tenga TOT.
- Con **timeout TOT**, los últimos 5 segundos pitan cada segundo si `Aviso timeout` está activo.
- En **DMR, NXDN y YSF**, el primer frame de voz de cada transmisión se envía como silencio AMBE+2 (`0xB9 0xE8 0x81 0x52 0x61 0x73 0x00 0x2A 0x6B`) en lugar de basura o de reutilizar el último frame de la transmisión anterior.

---

## 7. Exploración (scan) y bloqueos

<img src="manual/es/scan.png" alt="Scan">

- **`SK1 + ▲`** explora hacia arriba y **`SK1 + ▼`** hacia abajo. En modo canal se explora la zona (se saltan canales con `Salto zona`; en Todos canales los que tienen `Saltar todo`); en VFO se explora entre los límites de scan (sin límites: toda la banda).
- En modo canal, la tarjeta de scan reemplaza a la frecuencia TX y muestra: amarillo «Explorando», azul «En pausa», verde «En pausa N s» o «Señal, en espera», gris «Parado en señal», con la ayuda de teclas del momento. En VFO se muestra la página de espectro y cascada (ver más abajo).
- En modo canal, mientras explora: `▲`/`▼` pausan; de nuevo continúan ese sentido; la perilla sigue al siguiente; `*` sobre una señal bloquea ese canal/frecuencia (**corto**: temporal hasta apagado, hasta 64; **largo**: permanente —pone `Salto zona`/`Saltar todo` en el codeplug o guarda la frecuencia VFO, hasta 32). El scan continúa y muestra cuántos está bloqueados. **PTT** detiene el scan y transmite; cualquier otra tecla lo detiene. En VFO, las teclas de la página de espectro se describen en la subsección siguiente.
- **Lockout** en la edición del canal/VFO (Off / Temp / Permanent) bloquea el canal o frecuencia actual.
- **Menú → Bloqueos scan** muestra todos los bloqueos con su tipo a la derecha: `Temporal`, `Fijo` (frecuencia VFO guardada), `Salto zona`, `Saltar todo` y grupos P25 bloqueados (`P25 TG …`). La tecla de menú sobre una fila lo desbloquea; la última fila desbloquea todos.
- Opciones de radio: `Demora scan`, `Tiempo scan`, `Modo scan` (Mantener/Pausa/Parar) y `Scan al inicio`.
- Los canales DMR, P25 y NXDN tardan al menos 50 ms cada uno; donde la fuerza de la señal sube sobre el piso de ruido, el scan espera hasta 0,4 s para el sync DMR (P25: una unidad de datos) y luego hasta 2 s para el audio, para detenerse también en medio de una llamada.
- Los repetidores **RAS** necesitan **CRC DMR = No** (Opciones radio): sin eso la radio detecta el sync DMR, espera 2 s a que llegue un audio que no valida y sigue de largo, por lo que cada canal RAS se siente lento y se saltea.

### Scan VFO con espectro y waterfall

En el VFO, el scan usa un **barrido rápido del receptor** (una copia FM solo recepción, sin tonos, con 10 ms de espera por punto) y dibuja una página de espectro y cascada en lugar de la pantalla normal del VFO. El scan de canal conserva la tarjeta de estado de siempre.

- **Pantalla**: encabezado `VFO A  Explorando` (o `En pausa`) con el rango `x - y`; 110 barras verticales (2 px cada una) con el nivel en dBm y debajo la **cascada (waterfall)**, donde cada pasada completa baja una fila. El cursor blanco lleva una etiqueta con su frecuencia; las marcas rojas señalan señales y la línea punteada ámbar es el umbral con su valor en dBm.
- **Parte inferior**: mientras barre muestra `Señales recientes` (hasta 4 guardadas; 3 filas visibles) con frecuencia o canal, nivel en dBm y `xN` (veces detectada). Con parada por señal muestra la frecuencia o el canal en grande, el nivel y lo decodificado: llamante y datos en digital, o chips de modo/ancho y tono en FM.
- **Teclas**: `▲/▼` ajustan el **umbral** en pasos de 2 dB (−130 a −50 dBm; por debajo de −130 queda en `No`), `◀/▶` pausan el barrido o lo reanudan en esa dirección, la perilla mueve el cursor mientras barre, `*` sobre una señal detenida la salta (corto: temporal hasta apagar; mantenido: permanente) y **PTT** detiene el scan y transmite. Retorno sale del scan.
- **Ajustes scan**: una pulsación corta de la tecla de menú abre `Ajustes scan` con `Parar en señal`, `Modo scan`, `Demora scan`, `Umbral`, `Scan desde`, `Scan hasta`, `Paso` y `Bloqueos scan`; al salir reanuda el scan. El rango (`Scan desde`/`Scan hasta`) se cambia de 1 MHz por paso (con `SK1`/`SK2` mantenidas, al paso del VFO).
- **`Parar en señal`** (No por defecto): con **No**, el barrido sigue pasando y la perilla elige el cursor; una pulsación **larga** de la tecla de menú termina el scan y sintoniza la frecuencia del cursor (si esa barra tiene un pico de al menos 8 dB sobre el piso de ruido, el punto más fuerte). Con **Sí**, el scan se detiene en la señal y el VFO queda en esa frecuencia; `▲/▼` o la perilla reanudan el scan.
- **Prueba por cable**: `spectrum FIRST STEP COUNT SETTLE` (COUNT 2–160, SETTLE 1–200 ms), `spectrum read` y `spectrum off`; ver `docs/cli.md`.

<img src="manual/es/scan-lockouts.png" alt="Bloqueos de scan">

---

## 8. Doble escucha (dual watch)

<img src="manual/es/dual-watch.png" alt="Doble escucha">

Se vigilan dos caminos a la vez, cada uno puede ser **cualquier canal o VFO A/B** (incluso el mismo).

- **Encender**: **SK2 + atrás** en la pantalla de canal o VFO, o el mosaico `Dual` de la edición del canal o VFO (perilla a `Sí`, luego retorno). El canal/VFO en uso queda como camino seleccionado arriba; el otro es el último usado (la primera vez VFO A, o VFO B si A está en uso).
- **Seleccionar**: ▲/▼ eligen el camino superior/inferior, enmarcado en color de acento con la etiqueta roja `TX` a la derecha del encabezado (con el teclado bloqueado sin PIN las flechas simples quedan bloqueadas; `SK2 + ▲/▼` cambian de camino superior/inferior sin desbloquear). En modo `Dual fijo`, al cambiar de camino la radio escucha el nuevo al instante.
- **Dual fijo (manual)**: mantener la tecla de menú en la pantalla de canal o VFO y poner el mosaico `Dual fijo` (solo aparece con el doble escucha encendido) en `Sí`. La radio escucha **solo el camino seleccionado** y no alterna; `▲/▼` cambian de camino y pasan a escuchar el otro al instante, para intercalar las dos escuchas a mano (con el teclado bloqueado sin PIN se cambia igual con `SK2 + ▲/▼`). En la barra de estado aparece `Mantener`. Al apagar el doble escucha vuelve a alternar.
- **Cambiar el camino seleccionado**: igual que en canal/VFO (perilla, dígitos, ▶◀, `SK1+*`, etc.). La tecla de retorno alterna canal/VFO (mantenida: VFO A ↔ B). Un camino APRS decodifica los paquetes mientras el dual watch permanece en él.
- **APRS en segundo plano (r4)**: con **Opc. APRS → RX freq** y **RX auto** en On, la radio escucha APRS en el camino sintonizado en RX freq durante 1 s por turno sin modificar los caminos del dual watch. Se pausa mientras un camino recibe; un camino ya sintonizado en RX freq permanece 1 s para completar la trama.
- Sin `Dual fijo`, se vigilan por turnos; si un camino tiene señal se mantiene mientras dura y un momento después. Un camino P25 puede ser canal de control de trunking: su tarjeta muestra **CC** mientras se oye el canal de control (HOLD mientras se sigue un grupo) y la señal de ese canal en su barra S, medida la última vez que la radio estuvo en él, también mientras se escucha el otro camino.
- Tarjetas: número de canal o VFO, modo y potencia, nombre, RX/TX, timeslot/color/grupo o tono/squelch y barra S. En P25 muestra el grupo (el nombre de su contacto; durante una llamada, el de la llamada). En una recepción sin contacto pero con lista TG, la línea muestra el nombre de la lista y TG None. Con señal: borde verde, tarjeta tenue verde, otro atenuado; en DMR el indicativo reemplaza al nombre y el ID va a la derecha.
- **Transmitir**: por el camino seleccionado; dentro de los 10 s posteriores a una señal en el otro camino, el PTT responde en ese camino (etiqueta `TX`).
- **Apagar**: `SK2 +` tecla de retorno, o mosaico `Dual` a `No`; iniciar un scan lo pausa: vuelve al detenerlo, en el canal donde paró (la opción sigue encendida). Al apagar el doble escucha, `Dual fijo` vuelve a `No` (al encenderlo de nuevo alterna). Se conserva al apagar la radio.

---

## 9. Contactos y destinos de llamada

### Entrada de número (`#`)

<img src="manual/es/number-entry.png" alt="Entrada de número DMR"> <img src="manual/es/dtmf-entry.png" alt="Entrada DTMF">

- **`#`** en pantalla principal: ciclo `TG → PC → Llamar a todos → contacto`. ▲▼ suman/restan 1. La tecla de menú confirma: un TG, PC o Llamar a todos (16777215) reemplaza al contacto del canal por ahora; un contacto también trae su timeslot.
- En FM, `#` abre el ingreso DTMF: dígitos, `*` y `#` escriben el código, ◀ borra, menú envía. La temporización DTMF se configura en el CPS.

### Lista rápida (`SK2 + #`)

<img src="manual/es/contact-quicklist.png" alt="Lista rápida de contactos DMR"> <img src="manual/es/dtmf-quicklist.png" alt="Lista rápida DTMF en FM">

En un canal digital, `SK2 + #` abre la lista rápida de contactos DMR; en un canal FM abre la lista de contactos DTMF (si está vacía, muestra `Lista vacía`). Elegí un contacto y pulsá la tecla de menú: se convierte en el destino de transmisión actual.

### Menú → Contactos

<img src="manual/es/contacts-menu.png" alt="Menú Contactos"> <img src="manual/es/contact-list.png" alt="Lista DMR"> <img src="manual/es/dtmf-contacts.png" alt="Contactos DTMF"> <img src="manual/es/new-contact.png" alt="Nuevo contacto">

- **Contactos DMR**: lista de contactos; `#` cambia el tipo (grupo / privado / llamar a todos); menú abre acciones: Selecc. TX, Editar contacto, Eliminar (pide confirmación; un TG usado por una lista RX no se puede borrar).
- **Contactos DTMF**: números DTMF para FM.
- **Nuevo contacto**: nombre (letras en las teclas numéricas), número, tipo y timeslot; menú guarda.

---

## 10. Menú principal

Se abre pulsando la **tecla de menú** desde una pantalla principal.

<img src="manual/es/main-menu.png" alt="Menú principal">

El menú es una página de íconos: las flechas mueven, la tecla de menú abre el seleccionado y **1 - 9** lo abren
directo por su posición (1 arriba a la izquierda, 9 abajo a la derecha). Retorno vuelve.

Íconos: **Zona, Contactos, Últ. escuchado, Mensajes, APRS, Radio FM, Herramientas, Opciones, Acerca de**.
**Herramientas** reúne **RSSI, Detección de freq, Bloqueos scan, Copiar freq, GPS, Satélite, ACARS y Juego**.
**Acerca de** reúne **Info radio, Info firmware y Calibración**.

### Zona

<img src="manual/es/zones.png" alt="Zonas"> <img src="manual/es/zone-edit.png" alt="Editar nombre de zona">

Elija la zona; `Todos canales` incluye todos los canales del codeplug. Un canal existente se puede agregar a una zona desde su edición (`Add zone ›`). Al final de la lista están `New zone` / `Edit zone` (crear/renombrar zona; pueden aparecer en inglés según el paquete de idioma instalado): nombre en mayúsculas con dígitos; retorno borra el carácter anterior (mantenido o vacío cancela), `SK2 + ◀` borra; menú guarda. El orden de canales se edita con el CPS.

### RSSI

<img src="manual/es/rssi.png" alt="RSSI">

dBm en grande, medidor S, frecuencia y modo. `*` alterna lecturas crudas de señal y ruido.

### Radio FM (SK1)

<img src="manual/es/fm-radio.png" alt="Radio FM">

Radio de difusión FM 87–108 MHz: frecuencia arriba a la izquierda con nombre RDS, señal arriba a la derecha, dial 88–108 al centro, texto RDS debajo y estéreo en la barra de estado.

- Perilla o ◀▶: pasos de 100 kHz; `#`/`*`: búsqueda arriba/abajo; dígitos: frecuencia (`999`=99.9 MHz, `1071`=107.1 MHz).
- Tecla de menú: squelch on/off.
- Retorno, `SK1` o PTT: salir (apaga receptor). Frecuencia y squelch se conservan.

### Info firmware

<img src="manual/es/firmware-info.png" alt="Info firmware">

Versión (commit git), fecha/hora de compilación, chip, modelo y créditos.

### Últ. escuchado

<img src="manual/es/last-heard.png" alt="Últ. escuchado">

Dos líneas por llamada: llamante (indicativo y nombre o ID), grupo y timeslot, y hace cuánto. Si se conoce la posición se muestra distancia y dirección o coordenadas (de GPS Info de la llamada o de reportes LRRP, incluidos los APRS sobre DMR). ▲▼ mueven (`SK2 + ▲▼`: primero/último); menú transmite a ese grupo desde ahora (`SK2 +` menú: llamada privada al llamante); `#` mantenido borra la lista. En una entrada APRS, la tecla de menú abre los detalles de la estación; **`SK2` + menú** pide confirmación y borra esa estación escuchada (r4). Un llamante NXDN se guarda separado de otro modo con el mismo número, y un ID MDC1200 recibido en FM también queda en la lista.

### Messages (Mensajes)

<img src="manual/es/messages-menu.png" alt="Mensajes"> <img src="manual/es/messages-inbox.png" alt="Bandeja de entrada"> <img src="manual/es/messages-outbox.png" alt="Salida"> <img src="manual/es/messages-read.png" alt="Leer mensaje"> <img src="manual/es/write-message.png" alt="Escribir mensaje"> <img src="manual/es/messages-quicktexts.png" alt="Textos rápidos">

Menú con **Inbox**, **Outbox**, **Write message** y **Quick texts** (los rótulos pueden aparecer en inglés según el paquete de idioma instalado). Cada bandeja guarda 32 mensajes; al llenarse, reemplaza el más viejo. En canales DMR envía mensajes DMR; en M17, mensajes M17; en APRS, mensajes APRS. Otros modos no pueden enviar.

- **Inbox / Outbox**: dos líneas por mensaje (quién y cuándo; en salida el estado: Enviando/Enviado/Entregado/No enviado) y comienzo del texto. Los no leídos llevan sobre. ▲▼ selecciona y la tecla izquierda lee.
- **Lectura**: título con remitente, modo, ID y hora; texto con salto de línea; ▲▼ desplaza. La tecla izquierda **responde** en Inbox o **reenvía** en Outbox. Mantener `SK2` convierte la tecla izquierda en **Borrar** (pide confirmación).
- **Escritura**: fila superior `Para`: en DMR se escribe el ID con dígitos, `#` alterna grupo/privado, ◀ borra; en M17 se escribe el indicativo (vacío = todos). Debajo el texto: dígitos escriben letras/números (varias pulsaciones), `*` símbolos, `#` inserta texto rápido; ◀▶ mueven cursor, `SK2 + ◀` borra, `SK2 + ▶` inserta espacio; mantener ◀/▶ va al inicio/fin. El título cuenta caracteres (máx. 140). ▲▼ alterna `Para`/texto; tecla izquierda envía y muestra un aviso; queda en Outbox.
- **Quick texts**: textos predefinidos desde el CPS; al elegir uno se abre un mensaje nuevo con ese texto; escribiendo, `#` inserta otro. En un mensaje APRS, la lista empieza con consultas APRS integradas (r4): **Posición** `?APRSP`, **Estado** `?APRSS`, **Todo** `?APRS?`, **Clima** `?WX?` y **Ping** `?PING?`, seguidas de los textos del CPS.
- Formato SMS DMR (Opc. radio): **Motorola** (TMS, por defecto), **Hytera** o **DMR** (AnyTone). Se reciben mensajes de los tres.
- Mensajes APRS: la bandeja puede contener mensajes APRS recibidos; el envío sobre AFSK está disponible en un canal FM APRS (configuración APRS del CPS o **RX freq** puesta). El destinatario va en `Para`; las consultas dirigidas (`?APRSP`, `?APRSS`, `?APRS?`) piden posición/estado a esa estación y `?WX?` es la consulta general de clima del protocolo. Las respuestas llegan como mensajes APRS (con ACK/reintentos).

### Info radio

<img src="manual/es/radio-info.png" alt="Info radio">

Batería, hora, fecha, ubicación (localizador Maidenhead), gráfico de batería y tiempo encendido. La tecla de menú sobre hora, fecha o ubicación abre su página de edición con dígitos (menú fija; en ubicación ▲ elige latitud, ▼ longitud, `#` cambia N/S o E/W). El gráfico de batería registra un punto cada 40 s y conserva la escala de 6,4 a 8,2 V.

El porcentaje de batería sigue la curva de descarga de una batería **Li-ion 2S** (8,4 V = 100 %, 8,2 V = 90 %, 8,0 V = 79 %, 7,8 V = 62 %, 7,7 V = 52 %, 7,6 V = 40 %, 7,5 V = 27 %, 7,4 V = 15 %, 7,3 V = 8 %, 7,2 V = 5 %, 7,0 V = 2 %, 6,8 V = 0 %, en línea recta entre puntos), con promedio suavizado (~20 s), retención durante la transmisión e histéresis. Al bajar a **7,2 V** aparece el aviso **«¡BATERÍA BAJA!»** con un pitido (que se repite cada 2 minutos si no está transmitiendo ni suena audio) y el icono de batería toma el color de aviso; el aviso se borra al recuperar **7,4 V**.

### Satélite

<img src="manual/es/satellite.png" alt="Satélite"> <img src="manual/es/satellite-pass.png" alt="Pase de satélite">

Requiere **hora y ubicación** (Info radio o GPS) y **keps** cargados por el CPS. Mientras calcula las órbitas muestra `Prediciendo` con una barra de progreso. Muestra los próximos pases de todos los satélites; al abrir uno se ve la órbita polar, azimut/elevación, máximo y frecuencias corregidas por Doppler (menú alterna voz / APRS / otra). La pantalla de pase sintoniza la radio con Doppler y el PTT transmite en la frecuencia corregida; en frecuencias APRS el PTT envía una baliza APRS a través del repetidor del satélite usando la configuración APRS del canal. En la pantalla de pase, ▼ alterna entre gráfico polar y medidor de señal de ancho completo. La lista solo muestra pases cuyo máximo supera el filtro de elevación (encabezado lo indica); `#` enciende/apaga el filtro. El umbral se ajusta en Opc. generales → `Sat filter elevation` (0°–89°, por defecto 20°). Detalles completos en la sección 14.

### GPS

<img src="manual/es/gps.png" alt="GPS">

Gráfico del cielo (GPS azul, BeiDou naranja, llenos cuando se usan), barras de señal de satélites, latitud/longitud, satélites, altitud, hora UTC y local y localizador Maidenhead del fix arriba a la izquierda. **La tecla de menú enciende/apaga el GPS.** ◀/▶ (o la perilla) alternan latitud y longitud entre grados decimales, grados/minutos/segundos y, con fix, las páginas QR de nuestra propia posición para Android, iPhone y datos APRS. Con fix, el reloj se ajusta desde GPS (si la radio aún no tiene una hora válida, se usa la hora del módulo aunque no haya fix); APRS y satélites pueden usar la ubicación del GPS.

### Game (Juegos)

<img src="manual/es/games-menu.png" alt="Menú Juegos"> <img src="manual/es/game-pacman.png" alt="Pac-Man"> <img src="manual/es/game-tetris.png" alt="Tetris"> <img src="manual/es/game-snake.png" alt="Snake">

Tres juegos integrados:

- **Pac-Man**: flechas dirigen; `OK` (verde) reinicia tras fin del juego; retorno vuelve al menú.
- **Tetris**: ◀▶ mueven, ▼ baja una fila, ▲ (o `2`, o verde) gira la pieza, `5` la suelta; retorno vuelve.
- **Snake**: flechas (o `2/4/6/8`) giran; la comida alarga y acelera; retorno vuelve; verde reinicia.

### Bloqueos scan y Freq copy

<img src="manual/es/scan-lockouts.png" alt="Bloqueos scan">

**Bloqueos scan** lista todos los bloqueos de exploración (ver sección 7). **Freq copy** abre la copia de frecuencia (sección 11).

---

## 11. Copia de frecuencia

<img src="manual/es/freq-copy.png" alt="Copia de frecuencia"> <img src="manual/es/freq-copy-scan.png" alt="Copia de frecuencia buscando">

Pantalla independiente (accesible desde Menú → `Freq copy` o `SK1 + 4`) para copiar la señal de otra radio:

- Al entrar empieza a buscar automáticamente. La **Banda** (VHF/UHF) se cambia con ◀ ▶ o la perilla cuando está detenida; `#` cambia de banda y vuelve a iniciar la búsqueda.
- El chip FD6818 barre la banda y encuentra la portadora; luego busca el tono CTCSS/DCS del chip. Muestra Frecuencia, Tono RX, Estado (`Buscando`, `Encontrado`, `Sin señal`, `Guardado`) y, si corresponde, el código DCS inverso equivalente (`Inversa`).
- Tecla verde: `Iniciar` (si está detenida), `Parar` mientras busca, o `Guardar` cuando encontró la señal (guarda un canal nuevo con frecuencia y tono; avisa `Guardado`).
- Con una señal encontrada, `*` repite la búsqueda desde la frecuencia actual. Retorno o PTT salen de la pantalla.

---

## 12. Opciones

**Menú → Opciones**. Las páginas de ajustes están agrupadas con títulos y la fila seleccionada se muestra enmarcada
(con deslizador, opciones a ambos lados o el valor grande entre flechas). En todas las listas: ▲ ▼ elige,
**◀ ▶ (o la perilla) cambia el valor**, la tecla de menú entra a una sublista o ejecuta una acción (no cambia el valor
por sí sola), retorno vuelve. Los cambios se aplican y guardan al apagar; **el CPS no lee ni escribe estos ajustes**.
Los dígitos filtran o seleccionan filas según la pantalla.

<img src="manual/es/options.png" alt="Opciones"> <img src="manual/es/options-2.png" alt="Opciones, segunda página">

### Opc. generales

<img src="manual/es/options-general.png" alt="Opciones generales"> <img src="manual/es/options-general-2.png" alt="Opciones generales 2"> <img src="manual/es/options-general-3.png" alt="Opciones generales 3">

| Fila | Descripción |
|---|---|
| Tecla larga / Rep. tecla | Tiempo de pulsación larga; intervalo de repetición de tecla mantenida |
| Bloq. auto / Auto lock PTT | Bloqueo automático de teclado/PTT tras tiempo sin uso; `Auto lock PTT` en Sí bloquea también el PTT; en No solo el teclado |
| PIN de bloqueo / PIN al encender / Cambiar PIN | Ver sección 16 |
| Modo Hotspot | No / MMDVM / BlueDV (sección 17) |
| Calib. bat. | Corrección de tensión de batería (±0,5 V) |
| Nivel eco | Ahorro de energía del receptor |
| Encendido seguro | Reservado: sin efecto por ahora |
| Auto apagado / APO con RF | Apagado por inactividad; con RF activo una señal cuenta como uso |
| Sat / Sat filter elevation | Sat reservado; elevación mínima del filtro de satélites (0–89°) |
| GPS | No / Sí / NMEA (frases NMEA por el cable) |
| Mantener menú | Sí: los menús abren donde quedaron, también tras apagar; No: solo hasta apagar |
| ID DMR usuario | Tu ID DMR; menú abre entrada numérica |
| ID NXDN | Tu ID NXDN (1–65535); 0 lo borra; si vacío se usa el ID DMR |

### Opc. radio

<img src="manual/es/options-radio.png" alt="Opciones radio"> <img src="manual/es/options-radio-2.png" alt="Opciones radio 2"> <img src="manual/es/options-radio-3.png" alt="Opciones radio 3">

| Fila | Descripción |
|---|---|
| Extended RX | Habilita bandas de recepción extendidas (16–65, 180–200, 520–740 MHz), solo RX |
| Lím. banda | No / Sí (bandas de radioaficionado) / CPS |
| Filtro tiempo | Tras oír un grupo DMR, solo se oye ese durante este tiempo |
| Demora scan / Tiempo scan / Modo scan / Scan al inicio | Ver sección 7 |
| Pant. inicio | Pantalla y melodía de arranque (desactivado por defecto) |
| Squelch VHF / 220 / UHF | Squelch por defecto de cada banda (50 % nuevo; 0 % abierto; 65–100 % máximo) |
| PTT fijo | Un toque inicia TX y otro la detiene; requiere TOT del canal |
| Permitir PC | No / Sí / PTT: comportamiento de llamadas privadas, PTT devuelve llamada |
| Pot. defecto | Potencia de canal nuevo y VFO por primera vez |
| Pot. a todos | Aplica la potencia por defecto a todos los canales y VFO A/B (pide confirmación) |
| Pot. usuario | Ajuste PA de la potencia «usuario» (+W-) 0–4100 (pasos de 10 con SK2) |
| CRC DMR (DMR crc) | No: ignora errores CRC de datos DMR (necesario para repetidores RAS) |
| DMR SMS format | Motorola / Hytera / DMR |
| P25 VC hang | Tiempo que permanece en canal de voz P25 tras llamada (0,4 s por defecto; 1/2/3/5/10 s) |
| SSB TX | Sí: permite transmitir en USB/LSB (experimental; se apaga al encender) |

Los repetidores RAS necesitan `CRC DMR = No`: su CRC de LC se calcula con una clave secreta, así que la comprobación estándar falla a propósito. El FEC sigue funcionando; solo se omite la comprobación final del CRC.

Niveles de potencia: 50 mW, 500 mW, 1 W, 2 W, 3 W, 4 W, 5 W, 7 W, 10 W, +W-. Cada canal/VFO guarda su potencia.

### Opc. pantalla

<img src="manual/es/options-display.png" alt="Opciones pantalla"> <img src="manual/es/options-display-2.png" alt="Opciones pantalla 2"> <img src="manual/es/options-display-3.png" alt="Opciones pantalla 3">

- **Brillo**, **Brillo noch** (noche), **Brillo mín.** (luz cuando está «apagada»), **Modo** (Auto/Squelch/Manual/Botones), **Tiempo apagado**, **Noche auto**. En modo **Manual**, `SK1 + ▶` (**Luz de fondo sí/no** en Opc. teclas) enciende y apaga la luz desde cualquier pantalla, también con el teclado bloqueado; en los demás modos cualquier tecla la enciende.
- **LEDs**, **Standby LED** (parpadeo verde cada 4 s sin recepción), **Zona horaria auto**, **Zona horaria** (paso de hora, cuarto con SK2), **Hora** (UTC/local).
- **Lugar llamante** (ciudad/estado del llamante DMR; el país siempre se muestra), **P25 ID lookup**, **Últ. llamadas** (últimos dos llamantes en canal DMR/P25), **GPS en FM** (muestra la posición GPS propia en grados/minutos/segundos en canales FM y en la pantalla de transmisión FM; Sí por defecto).
- **Hide freq** (Ocultar frec.: No / Dual Watch / Todo), **Style** (Estilo: Color / Classic), **Font size** (Tamaño letra: Normal / Large, menos filas y letra más grande en listas).
- **Tema**: Auto, Deep sea, Sunlight, Clear sky, Graphite, Night amber, High contrast, Peperina. Auto usa tema claro de día y oscuro de noche (con GPS/ubicación o 07:00–19:00).

<p align="center"><img src="manual/es/themes.png" alt="Los temas disponibles"></p>

Los temas disponibles son Deep sea (oscuro, azul marino), Sunlight (claro para exteriores), Clear sky (claro con azul real), Graphite (grafito y naranja), Night amber (ámbar sobre negro), High contrast (blanco y negro con amarillo) y Peperina (verde esmeralda). El tema Auto elige un tema claro de día y uno oscuro de noche; la noche automática usa el mismo horario para el brillo.

### Opc. sonido

<img src="manual/es/options-sound.png" alt="Opciones sonido"> <img src="manual/es/options-sound-2.png" alt="Opciones sonido 2"> <img src="manual/es/options-sound-3.png" alt="Opciones sonido 3">

| Fila | Descripción |
|---|---|
| Aviso timeout | Pitido en los últimos 5 s del TOT |
| Vol. aviso | Volumen de pitidos (p. ej. -6dB) |
| Aviso DMR / DMR air beep | Pitidos de llamada DMR y de inicio/fin de aire DMR |
| Aviso RX | Pitidos al recibir: Ninguno / Portadora / Talker / Talker+inicio / Ambos / Todos |
| Sound style / Roger style | Estilo de los tonos y patrón Roger (p. ej. Chirp / High beep / Mic-Mic!) |
| Tonos TX FM | Tonos de TX FM (ver abajo) |
| Mic digital / Mic FM | Ganancia de micrófono: Mic digital para todos los modos digitales (DMR, P25, NXDN, YSF, D-STAR, M17) y Mic FM para FM (dB) |
| Umbral VOX / Cola VOX | VOX: 0 = apagado; sensibilidad y tiempo de cola |
| Aviso audio | Silencioso / Pitido / Sin teclas |
| AGC RX DMR | Ganancia automática de voz digital recibida (DMR, P25, YSF, D-STAR, M17, NXDN) |
| Filtro ruido APRS (APRS denoise) | Reduce el zumbido de la CPU y el siseo en la FM de canales que reciben APRS; la estimación de ruido espera 100 ms de asentamiento del camino para que la reducción sea estable desde el arranque. En No, la FM sale directa del baseband |
| Sonido APRS (APRS sound) | Sí (por defecto): un canal que recibe APRS suena como cualquier canal FM (los paquetes se oyen); No: el altavoz queda en silencio en esos canales, pero los paquetes se siguen decodificando (Últ. escuchado, cartel), p. ej. una frecuencia APRS en VFO B en dual watch. La tecla Monitor igualmente lo abre |

**Tonos TX FM:**

<img src="manual/es/fm-tx-tones.png" alt="Tonos TX FM">

Inicio/Fín aire (se emiten al aire y los oye la otra estación), Nivel aire, Inicio/Fín local (solo en tu parlante), Vol. local, MDC1200 PTT ID (inicio/fin/ambos), Elim. cola (No / Fase 240° / 55Hz).

Patrón Roger **Mic-Mic!**: agradecimiento a **LU2HNC** por el aporte.

### Opc. teclas

<img src="manual/es/key-settings.png" alt="Opciones teclas"> <img src="manual/es/key-settings-2.png" alt="Opciones teclas 2"> <img src="manual/es/key-settings-3.png" alt="Opciones teclas 3"> <img src="manual/es/key-settings-4.png" alt="Opciones teclas 4"> <img src="manual/es/key-settings-5.png" alt="Opciones teclas 5">

Una fila por acción con sus teclas actuales (por defecto las de la sección 1); una pulsación larga se muestra como `long` después de las teclas (`SK2+Right long`).

- Menú sobre una fila y luego las nuevas teclas: SK1/SK2 mantenidas con otra tecla, corta o larga, o SK1/SK2 solas (solo corta). Retorno conserva las antiguas.
- No se pueden usar tecla de menú, retorno ni PTT; ▲▼ y dígitos solo con tecla lateral.
- Las teclas que pertenecían a otra acción se le quitan a esa acción. La última fila restaura los valores por defecto. Se guarda al salir. Entre las acciones están `Dual watch` (por defecto `SK2 + atrás`) y `Lista TG` (sin teclas por defecto).

### Language (Idioma)

La tecla de menú o ◀ ▶ cambia el idioma: English (integrado) y los idiomas cargados en la radio con el CPS de OpenDMR (página Languages, desde opendmr-languages). La fila se llama siempre `Language` para poder encontrarla desde un idioma que no leas. Si falta la fuente del idioma, el texto se ve `??` y el menú muestra su nombre en inglés.

### Calibración

<img src="manual/es/calibration.png" alt="Calibración">

Solo lectura: tabla de calibración de fábrica (ajuste de oscilador, nivel de recepción, potencias por frecuencia). **El firmware nunca modifica la calibración de fábrica.** La primera fila indica su origen: una dirección (sector original de stock, con copia propia), `Copy` (sector original sobrescrito; se usa la copia) o `Default` (ni original ni copia; tabla genérica). Si se restaura el sector original desde una copia de seguridad, se vuelve a usar desde el próximo arranque.

### Freq calibration (Calibración de frecuencia)

<img src="manual/es/freq-cal.png" alt="Calibración de frecuencia">

Corrige la frecuencia de tu radio contra otra estación de referencia (con GPS o calibrada). La corrección es en ppm y vale para RX y TX en todas las bandas; no modifica la calibración de fábrica.

1. Poné el VFO o un canal en la frecuencia de la estación de referencia y abrí Opciones → `Freq calibration`.
2. Pedile a la otra estación que transmita FM con PTT mantenido (sin hablar; sirve CTCSS/DCS). La radio escucha en USB 1,5 kHz abajo y mide la portadora dos veces por segundo, hasta ±1,2 kHz.
3. Muestra Station (frecuencia medida), Desfase (en Hz y ppm, mediana de las últimas 10 lecturas), Readings (lecturas), Dispersión y Correction actual. `No carrier` si aún no hay señal suficiente.
4. Con 10 lecturas, `Save` suma el desfase a la corrección; las lecturas reinician en la frecuencia corregida. Con corrección guardada y sin resultado nuevo, la tecla izquierda `Clear` la borra (pide confirmación).

### Opc. APRS

<img src="manual/es/options-aprs.png" alt="Opciones APRS"> <img src="manual/es/options-aprs-2.png" alt="Opciones APRS 2"> <img src="manual/es/options-aprs-3.png" alt="Opciones APRS 3"> <img src="manual/es/aprs-message.png" alt="Mensaje de estación APRS">

Ajustes de balizamiento y recepción APRS (ver sección 13 para el detalle de uso). Orden en pantalla:
- **RX APRS**: interruptor maestro de recepción APRS (Sí/No).
- **RX freq / Frec RX**: frecuencia de escucha APRS en 8 dígitos (10 Hz): `14439000` = `144.39000 MHz`; `0` la borra. Se edita con la tecla verde: dígitos, UP/DOWN mueven 100 kHz, verde guarda y rojo vuelve atrás.
- **RX auto**: On por defecto. Escucha RX freq automáticamente en segundo plano, con el dual watch apagado o encendido y sin modificar sus caminos: 1 s en APRS y 3 s en el canal, **en silencio** (no abre squelch, altavoz ni amplificador). Mientras el canal está recibiendo o transmitiendo en **cualquier modo digital** (DMR, YSF, P25, NXDN, M17, D-STAR) o hay portadora/PTT se queda en el canal y mantiene un **hang de 3 segundos** antes de retomar APRS; PTT, cambio de canal, scan, hotspot, baliza APRS o dual watch recibiendo tienen prioridad. Off apaga la escucha automática.
- **Modo**: Off / Manual (SK1+3 envía una) / PTT (después de cada transmisión) / Auto (por intervalo, con decaimiento) / Inteligente (SmartBeaconing).
- **Ubicación**: GPS o ubicación fija.
- **Callsign**: indicativo base de APRS editable en la radio (OK abre la edición; dígitos/letras con el teclado; OK guarda; vacío vuelve a seguir el nombre de radio del CPS).
- **SSID**: `CPS` o `0–15` (`CPS` sigue el SSID de la configuración APRS del canal).
- **APRS path**: `CPS`, `Direct`, `WIDE1-1`, `WIDE1-1,WIDE2-1`, `WIDE2-1`, `WIDE2-2`, `ARISS` o `APRSAT`; una ruta elegida acá se usa en todos los canales, `CPS` sigue la ruta del canal/configuración.
- **Message**: mensaje de estación editable (p. ej. `CPS` usa el comentario de la configuración del canal; si se edita, se guarda en la radio).
- **Enviar por**: AFSK / DMR / Ambos / YSF / Todos. **YSF**: incluir posición GPS en llamadas DN de YSF. **Pasarela**: ID DMR de la pasarela APRS (por defecto 222999).
- **Intervalo**, **Decaim.**, **Comprimir**; para Inteligente: **Tasa lenta**, **Tasa rápida**, **Vel. baja**, **Vel. alta**, **Áng. giro**, **Pend. giro** y **Tiempo giro** (valores SmartBeaconing; con `SK2` mantenido pasos grandes).
- **Enviar baliza**: envía una baliza manualmente al instante (`OK`).

### APRS satellite

<img src="manual/es/options-aprs-satellite.png" alt="APRS satélite">

- **ISS freq**: alterna 145,825 MHz (VHF clásico) / 437,825 MHz (UHF).
- **Alias**: ARISS para la ISS o APRSAT para otros satélites APRS.
- **Send sat beacon**: envía una baliza manual de posición por el alias seleccionado, un salto, en esa frecuencia, con la ubicación de la configuración APRS.

---

## 13. APRS

<img src="manual/es/channel-aprs.png" alt="Canal APRS"> <img src="manual/es/options-aprs.png" alt="Opciones APRS">

El canal de ejemplo de la radio está en **144.390 MHz FM APRS**. APRS funciona junto con la recepción normal.

### Balizas y recepción

- **Encendido/apagado general**: `SK1 + 1`. `SK1 + 3` envía una baliza manual en el acto. Con APRS apagado (o Modo Off) se detiene **toda** la recepción APRS (canal y segundo plano) y toda transmisión (balizas, mensajes, ACK y balizas satelitales).
- Los modos de baliza se configuran en **Opciones → Opc. APRS** o en el CPS (configuración APRS del canal). La frecuencia de baliza de la configuración (CPS) es donde se emite en todos los modos salvo PTT (allí sale en el canal tras cada transmisión). Un canal sin configuración APRS nunca baliza; un canal solo RX tampoco. Sin frecuencia de baliza, en los modos que no son PTT se usa la **RX freq** de Opc. APRS si está configurada; si no, un canal FM usa su propia frecuencia; DMR/P25/NXDN/AM/USB nunca balizan. El indicativo, SSID y la ruta APRS también se pueden fijar en Opc. APRS sin depender de la configuración del canal.
- Al emitir, la radio sintoniza FM en la frecuencia de baliza durante la trama y vuelve al canal; una llamada en curso puede retrasar la baliza. «Transmit QSY» en la configuración CPS agrega frecuencia/voz/tono/offset al comentario para que otras radios te respondan ahí.
- **Enviar por**: AFSK (por defecto, 1200 baudios en FM), DMR (reporte LRRP a la pasarela APRS en el timeslot y color del canal, espera canal libre hasta 2 s), YSF (ráfaga corta de posición DN, FT=7, que un MMDVM/YSFGateway puede subir), Ambos (AFSK+DMR) o Todos (AFSK + ruta digital propia del canal: DMR o YSF, nunca ambos a la vez).
- **Mensaje de estación**: editable en Opc. APRS → `Message` con el teclado; se guarda en la radio y reemplaza al comentario de la configuración del canal (vacío = volver a la del CPS).
- Las balizas se muestran en una burbuja: «APRS Sending…», «APRS Sent», «Channel busy, not sent», «Not sent», «No fix». Se cierra sola o con cualquier tecla.
- **RX APRS**: con el interruptor maestro activo (o `SK1+1`), en un canal APRS analógico se decodifican los paquetes. Al recibir una baliza se abre automáticamente la pantalla de **datos de la estación** (posición, distancia/dirección, tiempo, comentario); ▲▼ cambia a otra estación escuchada; retorno cierra. Desde **Últ. escuchado**, la tecla de menú sobre una entrada APRS abre esa pantalla.
- **Audio y filtro de ruido**: la FM de un canal APRS se reproduce con reducción de ruido (zumbido de la CPU, GPS y siseo) activada por defecto; se ajusta en **Opciones → Opc. sonido → `Filtro ruido APRS`** (`Sí`/`No`). La estimación de ruido toma como referencia los primeros 100 ms de asentamiento del camino para no arrancar con el ruido mal medido.
- **Frecuencia de escucha y escucha en segundo plano (r4/r4-2)**: en **Opciones → Opc. APRS** se configura **RX freq** (frecuencia APRS, p. ej. `14439000`) y **RX auto** (On/Off). Un canal FM o VFO sintonizado en RX freq recibe APRS aunque no tenga configuración APRS del CPS. Con **RX auto** en On, estando en un canal que no es FM en esa frecuencia (por ejemplo un **canal DMR o YSF en modo simple**) la radio alterna automáticamente 1 s en APRS y 3 s en el canal; la escucha es **silenciosa** (decodifica sin sonido de paquete) y las balizas aparecen en **Últ. escuchado**/banner. Mientras el canal tiene una llamada o transmisión en **cualquier modo digital** (DMR, YSF, P25, NXDN, M17, D-STAR) se queda en el canal sin interrumpirla, y al terminar espera **3 s de hang** antes de volver a APRS; con un solo receptor, una baliza que caiga en la ventana de 3 s del canal se puede perder. En dual watch no se tocan los dos caminos: se puede elegir otro canal secundario y APRS sigue escuchándose aparte; si el otro camino está recibiendo, APRS se pausa.
- **QR de la estación**: en la pantalla de datos, la **tecla de menú** abre la pantalla QR con páginas para escanear con el teléfono: mapa Android (`geo:`), mapa iPhone (`https://maps.apple.com/...`) y **Datos APRS** (JSON `{"call":...}` con `lat`, `lon`, `alt` en metros y `cmt`), para apps propias. ◀▶/▲▼/perilla cambian de página; retorno cierra. Para el formato exacto del JSON ver `docs/aprs-qr-data.md`.
- **QR de nuestra posición**: en la pantalla GPS, con fix, ◀/▶ (o la perilla) pasan de grados decimales a grados/minutos/segundos y después a las mismas páginas QR de nuestra propia posición (indicativo de APRS configurado, coordenadas y altura del GPS). Sin fix solo alterna decimal/DMS.

<img src="manual/es/aprs-qr-data.png" alt="Pantalla de datos APRS en QR (página 3/3)">

### Mensajes APRS

El servicio de mensajes APRS integra recepción, ACK automático, reintentos y envío en la pantalla **Messages**. Los mensajes APRS recibidos pueden verse en Inbox; para enviar en un canal APRS se usa Write message (el indicativo del destinatario se escribe con dígitos; `*` escribe guion en el campo indicativo) y la radio usa la configuración APRS del canal o la frecuencia de escucha **RX freq** si está puesta. El intervalo de mensaje se ajusta en Opc. APRS (`Int. mensaje`).

En un mensaje APRS, al pulsar `#` en el texto aparecen primero las consultas APRS integradas (**Posición** `?APRSP`, **Estado** `?APRSS`, **Todo** `?APRS?`, **Clima** `?WX?`, **Ping** `?PING?`) y después los textos rápidos del CPS. Se envían al indicativo de `Para`; las respuestas llegan a la bandeja de Mensajes. Las consultas dependen de que la estación consultada las responda; `?WX?` es la consulta general de clima.

---

## 14. Satélites

<img src="manual/es/satellite.png" alt="Satélite"> <img src="manual/es/satellite-pass.png" alt="Pase de satélite">

La pantalla de satélites calcula los pases a partir de los **keps** cargados con el CPS y la hora/ubicación de la radio (reloj ajustado, Info radio o GPS).

- **Lista de próximos pases** en orden de hora: ▲▼ mueven, la tecla de menú (verde) abre un pase, `#` enciende/apaga el filtro por elevación máxima. El filtro se configura en Opc. generales → `Sat filter elevation` (0° lista todos; por defecto 20°).
- **Pantalla de pase**: encabezado con el satélite y tiempo restante (y en la barra superior `SAT` y el tipo de frecuencia, p. ej. `Voces`), órbita polar (tramo sólido recorrido, punteado futuro), posición actual del satélite, azimut (Az), elevación (El), máxima elevación (Máx.) y frecuencias corregidas por Doppler (RX/TX con el desvío en kHz, p. ej. `+3.9k` / `-1.3k`). La tecla de menú alterna el tipo de frecuencia (voz / APRS / otra); ▼ alterna entre gráfico polar y medidor de señal de ancho completo; `*` muestra los pases de ese satélite uno a uno. La perilla y ◀▶ cambian el squelch (se muestra un momento).
- **Sintonía**: la pantalla de pase sintoniza la radio (FM 25 kHz en las frecuencias corregidas del tipo mostrado, con el CTCSS del satélite) y reajusta RX si se desvía 500 Hz; el PTT transmite en la frecuencia TX de ese momento. Al salir, vuelve al canal de origen.
- **APRS por satélite**: en frecuencias APRS, el PTT envía una baliza APRS a través del digipéater del satélite (como OpenGD77), usando la configuración APRS del canal nombrada como el satélite y la ubicación configurada. Si no hay configuración o posición, tono de error. Además, desde **Opciones → APRS satellite** se puede elegir ISS freq (145.825/437.825 MHz), Alias (ARISS/APRSAT) y enviar una baliza manual con `Send sat beacon`.
- **Sin keps**: la lista aparece vacía; hay que cargar los keps con el CPS (`tools/satellite/write_keps.py`).

---

## 15. YSF y WIRES-X

<img src="manual/es/channel-ysf.png" alt="Canal YSF"> <img src="manual/es/vfo-ysf.png" alt="VFO YSF"> <img src="manual/es/ysf-wiresx.png" alt="Pantalla YSF / WIRES-X">

Además de la voz YSF DN/VW (sección 4), la radio incluye pantalla de **WIRES-X** para salas y búsqueda por gateway:

- En modo **YSF**, `#` cicla entre **DG-ID**, entrada **DTMF de sala** (`#` + 5 dígitos, p. ej. `#12345`) y la pantalla **WIRES-X**.
- Al abrir muestra `YSF / WIRES-X menu`: desconectado (`Disconnected`), con `1 = request list` para pedir la lista de salas al gateway y la tecla verde `Connect`. La pantalla WIRES-X muestra la lista de salas que envía la pasarela (20 por página), la sala conectada y las acciones Conectar/Desconectar, Buscar salas, buscar por texto y reintentar. Se opera con la tecla verde (`OK`/Conectar), la roja (volver/borrar) y las flechas/perilla para navegar; el teclado escribe la búsqueda.
- **Favoritos**: `*` marca o quita la sala seleccionada; `#` abre la lista de favoritos (hasta 20, guardados en la radio). En favoritos, verde/1 conecta, `*` quita, `#` o rojo corto vuelve y rojo largo va al inicio.
- **Estado al entrar y timeout**: al abrir la pantalla WIRES-X la radio envía una consulta `DX` al gateway para conocer la sala realmente conectada (el estado local puede quedar desactualizado tras apagar o por un cambio hecho en otra parte); muestra `Consultando gateway ...` y, si se pulsa verde/1 mientras espera, la acción se ejecuta en cuanto llega la respuesta. Las consultas y respuestas usan un **timeout de inactividad de 6 s sin bytes**: si se agota, la consulta DX vuelve al estado anterior y las demás peticiones muestran `Sin respuesta`; una respuesta que sigue llegando mantiene viva la espera aunque tarde varios segundos. La radio no emite voz al entrar; si no hay gateway o resultados, muestra `Sin respuesta` / `Sin resultados`.
- Para configurar un canal YSF: usar VFO o cambiar el modo a YSF desde los detalles del canal (el CPS aún no crea canales YSF nativos).
- El hotspot con MMDVM/YSF puede mostrar llamadas YSF y el indicativo en la pantalla de hotspot (ver sección 17).

---

## 16. Bloqueo, teclas rápidas y ajustes de teclas

### Bloqueo de teclado

<img src="manual/es/keypad-lock.png" alt="Aviso de teclado bloqueado">

*(En la captura, el texto heredado del paquete de idioma instalado muestra `SK1 + *`; la combinación configurada actualmente es `SK1 + #`, cambiable en Opc. teclas.)*

- En el menú principal, `*` bloquea el teclado y `#` bloquea el PTT (de nuevo: desbloquea el PTT); luego vuelve al inicio.
- En pantalla principal, `SK1 + #` bloquea el teclado; de nuevo mientras está bloqueado lo desbloquea. En **Opc. teclas**, `Bloquear` y `Desbloquear` son dos filas configurables (por defecto ambas `SK1 + #`).
- Al bloquear/desbloquear aparece una burbuja con candado; mientras está bloqueado queda un candado ámbar en la barra de estado. Una tecla pulsada estando bloqueado muestra «Bloqueado SK1 + # para desbloquear».
- Sin PIN de bloqueo, algunas teclas siguen activas mientras está bloqueado, sin desbloquear: en la pantalla de canal, `SK2 + ▲ / ▼` cambia de zona y `SK1` solo pasa al VFO en uso con el canal actual (To VFO; desbloqueado, `SK1` solo abre la radio FM); en el VFO, `SK1` solo vuelve a la pantalla de canal; en dual watch, `SK2 + ▲ / ▼` cambian el camino superior/inferior (las flechas simples quedan bloqueadas también ahí). El resto de las teclas sigue bloqueado. Con PIN de bloqueo estas excepciones no se aplican: cualquier tecla pide el PIN.
- **Opc. generales → Bloq. auto** bloquea teclado y PTT tras un tiempo sin uso; con **Bloq. auto PTT** en No solo bloquea el teclado (salvo que haya PIN de bloqueo).
- Mientras el cable está en uso (CPS/actualización) la radio no se bloquea.

### PIN

- **PIN de bloqueo** y **PIN al encender** están apagados por defecto; se activan en Opc. generales (el primero pide nuevo PIN de 4–6 dígitos dos veces); **Cambiar PIN** cambia ambos.
- Con PIN de bloqueo, al bloquear (manual o auto) se bloquea también el PTT y se muestra la pantalla de bloqueo (hora, nada del canal); cualquier tecla pide el PIN. La recepción sigue; VOX no transmite. La radio arranca bloqueada.
- Con PIN al encender, la radio lo pide al arrancar con el receptor apagado; nada funciona hasta ingresarlo.
- Mientras espera PIN o está bloqueada con PIN, el cable no responde (ni CPS, ni actualización, ni hotspot). El CPS no cambia los PIN y la actualización los conserva.
- Cinco PIN erróneos seguidos: espera de 30 s.
- **No olvides el PIN.** Solo se borra por el bootloader del chip: apagar la radio, ejecutar `tools/debug/pin_wipe.py COMx`, encender (sin tecla) en 30 s. Borra solo el PIN (codeplug y ajustes quedan); apagar y encender.

### Teclas rápidas (`SK2 + dígito`)

- Sobre una fila de menú, contacto o zona: `SK2 + dígito` la guarda en ese dígito (pitido de confirmación).
- En pantalla principal: `SK2 + dígito` abre ese menú / va a esa zona / usa ese contacto.

### Ajustes de teclas

Ver **Opciones → Opc. teclas** en la sección 12.

---

## 17. CPS, hotspot y actualización de firmware

### Escribir el codeplug (CPS)

Usar el CPS de OpenGD77 (descargar de <https://www.opengd77.com/>; ver guía de instalación), tipo de radio **DM32/UV008**. Mientras lee o escribe, la radio muestra qué parte está procesando (canales, zonas, contactos, etc.) y el progreso; el CPS no lee ni escribe los ajustes del menú de la radio.

Escribe: canales, zonas, contactos, listas TG, contactos DTMF, configuraciones APRS, keps de satélites y base de IDs DMR (para nombres de llamantes).

### Base de IDs DMR con lugares

OpenDMR lee una base propia con indicativo, nombre, ciudad, estado y país de cada ID (lista RadioID, ~317 000 IDs en 3,5 MB). Se escribe por cable con Python 3 y pyserial:

```
py tools\ids\id_db.py build                  (descarga la lista de RadioID y genera ids.bin)
py tools\ids\id_db.py write COM6             (radio encendida y cable conectado)
```

`build --countries "Canada,United States"` filtra países (más chica y rápida). `build --nxdn` agrega la lista NXDN de RadioID (`nxdn.csv`: unos 20 000 IDs, 0,2 MB, todos), para que los llamantes NXDN muestren indicativo, nombre y lugar; un ID NXDN se busca solo entre esos IDs y uno DMR o P25 solo entre los IDs DMR de 7 dígitos. La página DMR IDs del CPS también puede agregar la lista NXDN. La primera escritura tarda ~3 minutos (el cable sube hasta 750 000 baudios; `--baud 250000` si no es fiable). Al reescribir una lista más nueva solo envía las partes cambiadas. Mientras está presente se usa en lugar de la base del CPS; la lista de RadioID no tiene apellidos.

### Hotspot DMR / YSF (MMDVM)

1. Opc. generales → `Modo Hotspot`: **MMDVM** o **BlueDV**.
2. Conectar el cable de programación y ejecutar MMDVMHost (o BlueDV) en la PC con el puerto serie del cable.
3. Cuando la PC empieza a hablar MMDVM, la radio muestra la pantalla de hotspot: llamadas entrantes/salientes o la IP del host, frecuencia y potencia. En YSF muestra las llamadas YSF y el indicativo.

Simplex (DMO); frecuencia, color code y potencia los fija el host. El hotspot termina cuando MMDVMHost queda callado 20 s; con BlueDV, con la tecla de retorno. El CPS funciona mientras el hotspot corre.

### Actualización de firmware

Con OpenDMR en ejecución y el cable conectado: `python tools\debug\fw_update.py`. Solo se escriben los sectores cambiados (~35 s), la pantalla muestra el progreso y la radio reinicia sola al final. Primera instalación y vuelta al firmware de fábrica: ver README / guía de instalación.

### Wallpapers e imagen de arranque

El paquete incluye la carpeta `Wallpaper/` (crédito **LU3EEW**) con tres fondos originales en PNG de formato 3:4 (`Wallpaper 1.png`, `Wallpaper 2.png`, `Wallpaper 3.png`) y sus versiones convertidas `Wallpaper 1.bin`, `Wallpaper 2.bin` y `Wallpaper 3.bin` para la imagen de arranque de OpenDMR/Peperina: 240×320, paleta de 16 colores, 38 432 bytes (32 bytes de paleta + 38 400 de píxeles a 4 bpp). La pantalla de arranque se activa con **Opciones → Opc. radio → `Pant. inicio`** (desactivada por defecto); sin imagen guardada la radio arranca directo en la pantalla principal.

Para convertir otra imagen (PNG, JPG o BMP):

```
py tools\image\mkboot.py imagen.png --bin salida.bin
```

`mkboot.py` también acepta `-o salida.h` para generar un header C y `--preview` para guardar una vista previa cuantizada a 16 colores. Más detalles en `Wallpaper/LEEME.txt`.

---

## 18. Límites actuales

- Sin avisos de voz (la radio no tiene datos de voz).
- La calibración de fábrica es de solo lectura: la potencia no se puede cambiar; la frecuencia se corrige contra otra estación (Freq calibration).
- `Encendido seguro` y `Sat` (Manual/Auto) aún no tienen efecto.
- **P25**: solo llamadas de grupo simplex en claro; los sistemas trunked solo se pueden seguir y escuchar (Phase 1, ver *P25 trunk following*); problemas conocidos en `docs/p25.md`.
- **NXDN**: NXDN48 y NXDN96 simplex en claro (voz EHR; sin EFR); sin trunking ni cifrado; el llamante se muestra por contacto privado, por la base de IDs (lista NXDN de RadioID si está escrita) o por su ID.
- **M17**: solo voz simplex y mensajes de texto (sin otros datos ni cifrado), siempre a ALL; la voz suena más apagada que DMR/NXDN (Codec 2 3200).
- **YSF**: voz DN/VW simplex, siempre a ALL; VW (velocidad completa, IMBE) se recibe y se transmite como opción Rate=VW; sin WIRES-X de Yaesu propietario más allá de la pantalla WIRES-X implementada; GPS solo en DN/V-D1 (no en VW); transmisión con GPS no probada con radio Yaesu.
- **D-STAR**: voz y mensaje (sin GPS/D-PRS ni datos rápidos); un solo repetidor (página General del CPS); YOUR solo en CPS; no reproduce tramas de tono.
- **APRS**: el envío por DMR es experimental; la confirmación de decodificación por una pasarela no está confirmada. El servicio de mensajes APRS está integrado. La escucha en segundo plano comparte el único receptor (1 s APRS / 3 s canal): una baliza que caiga justo en la ventana del canal se puede perder; se pausa mientras el canal recibe/transmite en cualquier modo digital (con 3 s de hang después) y mientras el dual watch recibe en el otro camino. Con APRS apagado se detiene toda recepción y transmisión APRS. Las consultas APRS dependen de que la otra estación las responda (`?WX?` es general).
- **Satélites**: requiere keps y hora/ubicación válidas; el filtro de elevación está activo por defecto si se configura un umbral.
- No totalmente probados en el aire todavía: CW ID del hotspot, pases satelitales, talkaround y orden por distancia.

---

*Capturas y manual en español generados conectando el handy por el cable (COM3) con las utilidades de `tools/debug`. Las imágenes están en `docs/manual/es/`.*
