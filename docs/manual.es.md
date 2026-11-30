# Manual de usuario de OpenDMR

Para el transceptor **Baofeng DM-32 / DM-32UV** con el firmware OpenDMR. Español: [manual.es.md](manual.es.md) · 中文版：[manual.md](manual.md).

Todas las imágenes son capturas reales de la radio (`tools/debug/fshot.py`, 240×320). La ubicación en las pantallas de GPS e información de radio está difuminada.

> Este manual corresponde al firmware 25340747 (2026-11-07). Instalación, actualización y retorno al firmware original:
> la [guía de instalación](installation.es.md).
> **Haz una copia de seguridad de ambos chips de memoria flash antes de flashear nada**: la copia contiene la calibración propia de esta radio.

## Contenido

1. [Teclas](#1-teclas)
2. [La pantalla](#2-la-pantalla)
3. [Modo canal](#3-modo-canal)
4. [Modo VFO](#4-modo-vfo)
5. [Recepción](#5-recepción)
6. [Transmisión](#6-transmisión)
7. [Escaneo](#7-escaneo)
8. [Doble escucha (Dual Watch)](#8-doble-escucha-dual-watch)
9. [Contactos y a quién llamamos](#9-contactos-y-a-quién-llamamos)
10. [El menú principal](#10-el-menú-principal)
11. [Opciones](#11-opciones)
12. [Bloqueo, teclas rápidas y configuración de teclas](#12-bloqueo-teclas-rápidas-y-configuración-de-teclas)
13. [CPS, punto de acceso (hotspot) y actualización de firmware](#13-cps-punto-de-acceso-hotspot-y-actualización-de-firmware)
14. [Limitaciones actuales](#14-limitaciones-actuales)

---

## 1. Teclas

| Tecla | Qué hace |
|---|---|
| **Tecla de menú** (izquierda, bajo la pantalla) | Menú / Aceptar. En las pantallas principales, una **pulsación corta abre el menú de esa pantalla** (menú rápido) y una **pulsación larga abre el menú principal** |
| **Tecla de retorno** (derecha, bajo la pantalla) | Atrás / borrar un dígito. **Pulsación larga: ir al inicio.** En la pantalla de canal, una pulsación corta va al VFO; en el VFO, vuelve al canal |
| ▲ ▼ | Cambiar de canal (modo canal), cambiar de frecuencia (VFO), moverse por listas |
| ◀ ▶ | Cambiar el valor de la fila seleccionada en las listas; en las pantallas principales, el grupo de llamada (DMR) o el squelch (FM) |
| Perilla | Igual que ▲ ▼ |
| SK1, SK2 (teclas laterales) | Solas tienen su propia función; mantenidas junto con otra tecla forman combinaciones (abajo) |
| PTT | Transmitir |
| Dígitos, *, # | Números de canal, frecuencias, cifras; atajos en las pantallas principales |

Las dos etiquetas de la barra inferior indican qué hacen la tecla de menú y la tecla de retorno en esa pantalla (Seleccionar, OK, Guardar, Editar, Atrás, Eliminar, ...).

### Atajos en las pantallas principales (por defecto)

Todos estos atajos pueden cambiarse en Opciones → Config. teclas (ver [12](#12-bloqueo-teclas-rápidas-y-configuración-de-teclas)).

| Teclas | DMR | FM |
|---|---|---|
| # | Introducir un grupo de llamada o un número de llamada privada (en YSF: el DG-ID) | Introducir DTMF |
| SK2 + # | Lista de contactos | Lista de contactos DTMF |
| # pulsación larga | Invertir el repetidor (solo en modo canal) | Igual |
| * | Timeslot | Ancho de banda 12.5 / 25 kHz |
| * pulsación larga | Volver al timeslot propio del canal (del VFO) | — |
| SK1 + * | Modo: FM → AM → USB → LSB → DMR → P25 → NXDN → M17 → YSF | Igual |
| ▶ / ◀ | Grupo de llamada + / − (a través de la lista de grupos RX) | Squelch + / − |
| SK2 + ▶ / ◀ | Potencia + / − | Igual |
| SK2 + ▶ pulsación larga | Potencia de usuario | Igual |
| SK2 + ▲ / ▼ | Zona + / − (modo canal); qué frecuencia cambian ▲ ▼ y la perilla, RX o TX (VFO) | Igual |
| SK2 solo | Volver a llamar al grupo de llamada recién escuchado | — |
| SK1 solo | Radio de difusión FM | Igual |
| SK1 + # | Bloquear el teclado; de nuevo mientras está bloqueado: desbloquear | Igual |
| SK1 + ▲ / ▼ | Escaneo ascendente / descendente | Igual |
| SK1 + 1 | Activar / desactivar APRS | Igual |
| SK1 + 3 | Enviar una baliza APRS ahora mismo | Igual |

**Lo que cambian las teclas en un canal es temporal**: el squelch, la potencia, el timeslot, el modo, el ancho de banda y un grupo de llamada o contacto elegido vuelven a los valores propios del canal al cambiar de canal, pasar al VFO, abrir los detalles del canal o apagar la radio; nada se escribe en el codeplug. Para cambiar un canal de forma permanente, usa los detalles del canal (SK2 + tecla de menú). El timeslot es el del canal: su contacto propio no lo cambia; un contacto elegido temporalmente (contactos, entrada con #, respuesta a una llamada o recorrer la lista de TG) aporta su propio timeslot. En un VFO, lo que cambian las teclas se conserva.

Además: SK2 + tecla de menú abre directamente los detalles del canal; SK2 + un dígito es una tecla rápida (ver [12](#12-bloqueo-teclas-rápidas-y-configuración-de-teclas)).

---

## 2. La pantalla

<img src="manual/en/channel-idle.png" alt="Pantalla de canal"> <img src="manual/en/main-menu.png" alt="Menú principal">

- **Barra de estado** (arriba, sobre la franja del tema): barras de señal (todas presentes, como en el medidor S, y las que tienen señal encendidas en blanco), timeslot `TS1`/`TS2`, código de color `CC1` (DMR), icono de escaneo, chincheta de GPS (con el GPS encendido: tenue mientras busca, encendida con fijación), hora y batería. Toda la barra se pone verde al recibir y roja al transmitir (el icono de transmisión sustituye a las barras de señal; nada más se mueve).
- **Área principal**: en la pantalla de canal, la zona y la posición, el nombre del canal (grande), la frecuencia, el grupo de llamada y el medidor S.
- **Barra inferior** (también sobre la franja): en las pantallas principales, el modo (`DMR`/`FM`/`AM`/`USB`/`LSB`), la potencia y el ancho de banda; en las listas, qué hacen las dos teclas.
- **Listas** (menús, ajustes): la barra de título muestra el nombre y la posición (`1/10`), la fila seleccionada aparece en el color de resalte del tema (cian en Deep sea), 7 filas por página y ▲ ▼ giran al llegar a los extremos.

Los colores significan algo: verde = recepción, rojo = transmisión, color de resalte = seleccionado / actual, ámbar = aviso (batería baja, escaneo, tiempo de transmisión próximo a agotarse). Los colores proceden del tema (Opciones de pantalla → Tema); las capturas de este manual usan Deep sea.

---

## 3. Modo canal

La radio arranca en modo canal (en el VFO si se apagó estando allí).

<img src="manual/en/channel-idle.png" alt="Pantalla de canal">

| Para | Teclas |
|---|---|
| Cambiar de canal | ▲ ▼ o la perilla |
| Ir al canal N de la zona | Escribir el número y pulsar la tecla de menú (la tecla de retorno cancela) |
| Cambiar de zona | SK2 + ▲ ▼, o menú principal → Zona |
| Grupo de llamada / squelch | ▶ ◀ |
| Potencia | SK2 + ▶ ◀ |
| Timeslot / ancho de banda | * |
| Ir al VFO | Tecla de retorno |
| Menú del canal | Tecla de menú |
| Detalles del canal | SK2 + tecla de menú, o la primera fila del menú |

### Menú rápido de canal (tecla de menú)

<img src="manual/en/channel-menu.png" alt="Menú rápido de canal"> <img src="manual/en/channel-menu-2.png" alt="Menú rápido de canal 2">

▲ ▼ eligen una fila, ◀ ▶ o la perilla cambian su valor (al instante, para que se oiga); la tecla de menú es Aceptar: conserva los cambios (o ejecuta la acción de la fila) y cierra el menú; la tecla de retorno es Cancelar: restaura los valores de cuando se abrió el menú y lo cierra. El menú rápido del VFO funciona igual.

| Fila | Qué hace |
|---|---|
| Doble escucha (Dual Watch) | Activa / desactiva la doble escucha (ver [8](#8-doble-escucha-dual-watch)) |
| Detalles del canal | Todos los ajustes de este canal (abajo) |
| Canal --> VFO | Copia este canal al VFO en uso y pasa al VFO |
| VFO --> Canal | Sobrescribe este canal con el VFO en uso (pide confirmación) |
| Filtro | Filtro de tono analógico: `CTCSS\|DCS` solo oye señales con el tono correcto; `None` oye todas |
| Filtro DMR | Ninguno / este grupo de llamada / este contacto / los grupos de llamada de la lista de grupos RX |
| Escáner CC | Activado: encuentra el código de color por sí solo (desactiva el filtro de código de color) |
| Filtro TS | Activado: solo se oye el timeslot del canal |
| Talkaround (habla directa) | En un canal de repetidor: transmite directamente en la frecuencia de recepción |
| Ordenar por distancia | Canales de la zona ordenados por distancia hasta ti (requiere tu posición) |
| Añadir a zona | Elige una zona y añade este canal al final (la zona en sí, no «Todos los canales») |

### Detalles del canal

<img src="manual/en/channel-details.png" alt="Detalles del canal 1"> <img src="manual/en/channel-details-2.png" alt="Detalles del canal 2"> <img src="manual/en/channel-details-3.png" alt="Detalles del canal 3"> <img src="manual/en/channel-details-4.png" alt="Detalles del canal 4">

Nombre, frecuencias de recepción y transmisión, modo, ID DMR, código de color (el NAC en un canal P25, el RAN en uno NXDN, el CAN en uno M17 y el DG-ID en uno YSF), timeslot, lista de TG, contacto, CTCSS/DCS de recepción y transmisión, ancho de banda, paso, tiempo de transmisión, solo recepción, omitir en la zona, omitir en todo, VOX, potencia del canal, squelch, pitido, eco, transmisión de talker alias en TS1 / TS2 y configuración APRS.

- ▲ ▼ eligen, ◀ ▶ o la perilla cambian;
- Las frecuencias y el ID DMR se escriben con los dígitos (8 dígitos, ◀ borra uno); ◀ ▶ en Rx / Tx ajusta Tx a Rx más el desplazamiento de repetidor;
- Nombre: letras en las teclas numéricas, ◀ ▶ mueven el cursor, SK2 + ◀ borra, SK2 + ▶ inserta;
- La lista de TG, el contacto y la configuración APRS se eligen por nombre;
- **La tecla de menú guarda** (en el codeplug) y vuelve al inicio; **la tecla de retorno sale sin guardar**.

---

## 4. Modo VFO

La tecla de retorno en la pantalla de canal va al VFO; otra pulsación vuelve al canal. Hay dos VFO (A y B): **mantén pulsada la tecla de retorno** para cambiar de uno a otro, o elígelo en el menú del VFO.

<img src="manual/en/vfo-idle.png" alt="VFO"> <img src="manual/en/freq-entry.png" alt="Introducir una frecuencia">

| Para | Teclas |
|---|---|
| Cambiar la frecuencia elegida | ▲ ▼ o la perilla (un paso) |
| Elegir la frecuencia de recepción / de transmisión | SK2 + ▲ / SK2 + ▼ |
| Escribir una frecuencia | Dígitos (p. ej. `43500000`: se aplica al octavo dígito o con la tecla de menú; la tecla de retorno borra uno) |
| Intercambiar Rx y Tx mientras se mantienen pulsadas | SK1 + SK2 |
| Modo: FM → AM → USB → LSB → DMR → P25 → NXDN → M17 → YSF | SK1 + * |
| Squelch (FM, AM, SSB) / grupo de llamada (DMR, P25, NXDN) | ▶ ◀ |

Ambas frecuencias se muestran en grandes dígitos: la de recepción con `RX` (verde) a su derecha y la de transmisión con `TX` (rojo). La que cambian las teclas aparece en blanco, con un ^ del mismo color bajo cada dígito cuyo paso cambia: un paso de 12.5 kHz marca del 2.º al 4.º decimal, 25 kHz el 2.º y el 3.º, 6.25 kHz del 3.º al 5.º, y 5 y 10 kHz un solo dígito. La línea superior muestra el VFO y el paso.

**AM, USB y LSB son solo de recepción** (el chip de RF solo puede transmitir FM): la barra inferior muestra `Rx Only` y el PTT indica "Cambia a FM o DMR". Su squelch se basa en la intensidad de señal (0 %: siempre abierto); se cierra después de que la señal permanezca por debajo durante 0.2 s (AM) o 0.5 s (USB, LSB), para que las pausas de la voz no corten el audio. En USB y LSB la perilla sintoniza a 100 Hz por paso; sintoniza primero la portadora suprimida (p. ej. 144.300 MHz) y luego ajusta un poco a un lado u otro hasta que la voz suene bien. El modo se conserva con el canal y el VFO; el CPS ve ese canal como analógico.

**108 – 137 MHz (banda aérea) es solo de recepción**, en cualquier modo: pon AM (SK1 + \*) para escuchar. El frontal de la radio está diseñado para 137 MHz en adelante, así que ahí es menos sensible; el PTT muestra "FUERA DE BANDA".

**P25** (voz convencional APCO P25 fase 1: simplex, llamadas de grupo, sin cifrar): la barra inferior muestra `P25`; bajo la frecuencia aparece el grupo de llamada, con el NAC a la derecha de su línea (p. ej. `NAC 293`).

- El **NAC** (código de acceso a la red, 12 bits en hexadecimal, 293 por defecto) funciona como el código de color de DMR: solo se reciben llamadas con el mismo NAC; `F7E` las recibe todas. Se ajusta en los detalles del canal (en un canal P25 la fila del código de color pasa a ser el NAC; ◀ ▶ avanza de 1 en 1 y, mantenido, de 0x10 en 0x10).
- El **grupo de llamada** se elige como en DMR (▶ ◀, escribirlo, contactos); solo se envían llamadas de grupo.
- Una llamada cifrada solo muestra un candado y no se reproduce. El CPS ve un canal P25 como DMR: **editar ese canal en el CPS puede cambiar su NAC**.
- Problemas conocidos y detalles técnicos: [docs/p25.md](p25.md) (en chino).

**NXDN** (NXDN48, 6.25 kHz, voz convencional simplex, sin cifrar): la barra inferior muestra `NXDN` y `6.25K`; bajo la frecuencia aparece el destino al que se transmite (una llamada de grupo o individual), con el RAN a la derecha de su línea (p. ej. `RAN 1`).

- El **RAN** (número de acceso de radio, de 0 a 63, 1 por defecto) funciona como el código de color de DMR: solo se reciben llamadas con el mismo RAN; 0 las recibe todas (y transmite 0). Se ajusta en los detalles del canal (en un canal NXDN la fila del código de color pasa a ser el RAN; ◀ ▶ avanza de 1 en 1 y, mantenido, de 8 en 8).
- El **destino** se elige como en DMR (▶ ◀, escribirlo, contactos): un grupo recibe una llamada de grupo, un contacto privado una llamada individual. Los ID NXDN tienen 16 bits: un grupo o contacto por encima de 65535 se envía mejor al grupo 1. Las llamadas individuales a otras radios no se reproducen.
- **Tu ID NXDN** se ajusta en Opciones generales → ID NXDN (de 1 a 65535; los ID NXDN se registran aparte de los ID DMR); si no se fija, se usa tu ID DMR (sus 16 bits bajos si supera 65535).
- Recepción: la radio graba el discriminador y demodula y decodifica por software; transmisión: nuestro propio codificador AMBE+2, con la desviación de ±1050 Hz de NXDN48. Probado con un hotspot MMDVM (0 % de errores de bit). Las llamadas cifradas no se decodifican.
- Las versiones del CPS posteriores a 0.7.1 admiten canales NXDN (modo, RAN, ID NXDN).

**M17** (4FSK, 12.5 kHz, voz simplex, Codec 2 3200): la barra inferior muestra `M17` y `12.5K`; bajo la frecuencia aparece el destino, `ALL`, con el CAN a la derecha de su línea (p. ej. `CAN 0`).

- El **CAN** (número de acceso al canal, de 0 a 15) se ajusta en los detalles del canal (en un canal M17 la fila del código de color pasa a ser el CAN). Se transmite con cada llamada; en recepción no se filtra por CAN, se reproducen todas.
- **Transmisión**: siempre a ALL (difusión), con el indicativo de la sección General del CPS. Una llamada recibida muestra el indicativo de quien llama en letras grandes.
- Recepción: demodulada y decodificada por software, como en NXDN; transmisión: nuestro propio codificador Codec 2 3200, cotejado con la implementación de referencia libcodec2 (tramas casi idénticas).
- **La calidad de voz todavía no es la que queremos**: Codec 2 3200 suena más apagado que el AMBE+2 de DMR y NXDN, con menos agudos.
- El CPS 0.10.0 y posteriores admiten canales M17 (modo, CAN).

**YSF** (Yaesu System Fusion, C4FM 4FSK, 12.5 kHz, voz simplex en modo DN, AMBE+2): la barra inferior muestra `YSF` y `12.5K`; bajo la frecuencia aparece el destino de transmisión `All` (ALL) y el DG-ID a la derecha de esa línea (p. ej. `DG-ID 0`).

- El **DG-ID** (de 0 a 99) se ajusta en los detalles del canal (en un canal YSF la fila del código de color pasa a ser el DG-ID); el valor por defecto es 0. Se transmite; en recepción no se filtra por él, se reproducen todas las llamadas y la pantalla de llamada muestra el de quien llama.
- **#** en una pantalla principal cambia el DG-ID: se muestra el actual, escribe los dígitos (el primero lo sustituye) o usa ▲ ▼ para sumar/restar 1, y la tecla de menú lo fija. En un canal es temporal (al cambiar de canal o apagar, vuelve el del canal); en un VFO se conserva.
- **Transmisión**: modo V/D 2 (DN en las radios Yaesu), siempre a ALL, con el indicativo de los ajustes General del CPS. Una llamada recibida muestra en letras grandes el indicativo de quien llama (si te unes a la llamada a mitad, el indicativo aparece al cabo de medio segundo).
- **Recepción**: se reproducen DN (V/D modo 2) y V/D modo 1. VW (voz a tasa completa, IMBE) se muestra pero no se reproduce (`VW` en la barra de estado).
- Se recibe por demodulación por software, como P25; se transmite con nuestro propio codificador AMBE+2 a la desviación de ±2.7 kHz de YSF. Probado con un hotspot MMDVM (descodifica nuestras transmisiones con un BER del 0.1 – 0.2 %) y con grabaciones reales de un Yaesu FTM-400D.
- El CPS todavía no admite canales YSF: usa el VFO, o cambia el modo de un canal a YSF en sus detalles, en la radio.

### Menú rápido del VFO (tecla de menú)

<img src="manual/en/vfo-menu.png" alt="Menú rápido del VFO"> <img src="manual/en/vfo-menu-2.png" alt="Menú rápido del VFO 2"> <img src="manual/en/vfo-menu-3.png" alt="Menú rápido del VFO 3">

| Fila | Qué hace |
|---|---|
| Doble escucha (Dual Watch) | Ver [8](#8-doble-escucha-dual-watch) |
| Detalles del canal | Todos los ajustes de este VFO (como los detalles del canal) |
| VFO B / VFO A | ◀ ▶ o la perilla cambian de VFO |
| Tx <--> Rx | Intercambia las frecuencias |
| Rx --> Tx / Tx --> Rx | Copia la frecuencia de recepción a la de transmisión, o al revés |
| Filtro, Filtro DMR, Escáner CC, Filtro TS | Igual que en el menú del canal |
| VFO --> Nuevo canal | Guarda el VFO como un canal nuevo ("Nuevo canal N", en Todos los canales); también se añade al final de la zona en uso, salvo que esté seleccionado Todos los canales |
| Rastreo de tono | Encuentra el tono CTCSS / DCS que usa la otra estación (cualquier tecla se detiene en el tono encontrado) |
| Lím. inf. escaneo = RX / Lím. sup. escaneo = RX | La frecuencia de recepción pasa a ser el límite inferior / superior del escaneo de VFO |

---

## 5. Recepción

<img src="manual/en/receive-vfo.png" alt="Recepción DMR en VFO"> <img src="manual/en/receive-channel.png" alt="Recepción DMR en canal">

- Al recibir una señal: toda la barra de estado se pone verde, las barras de señal se encienden y el valor del medidor S aparece en verde; por encima de S9, el exceso se muestra con cifras pequeñas rojas (`+xxdB`).
- Escala del medidor S: S1 equivale a -121 dBm, 6 dB por unidad y S9 a -73 dBm. Las barras de señal la siguen: una a partir de S1, todas a partir de S8. Un canal silencioso al aire libre muestra S0; en interiores, el ruido de ordenadores y otros aparatos electrónicos puede encender una o dos unidades.
- DMR, el panel de quien llama (sus líneas permanecen donde están, sea cual sea la información disponible):
  - el nombre del canal o VFO y, a la derecha, el ID DMR de quien llama;
  - el indicativo de quien llama, en grande (su ID DMR si no se conoce);
  - el nombre, la ciudad y el estado, el país (de la base de datos de ID DMR, ver [13](#13-cps-punto-de-acceso-hotspot-y-actualización-de-firmware); la ciudad y el estado pueden ocultarse: Opciones de pantalla → Lugar de quien llama). El país también se muestra sin la base de datos: procede de los 3 primeros dígitos del ID;
  - la posición: la chincheta se enciende cuando la llamada la incluye (ETSI GPS Info, tal como la envían otras radios), con la distancia y la dirección desde tu posición ("12.3 km NE"); sin tu posición, las coordenadas de quien llama;
  - el grupo de llamada (o el destinatario de una llamada privada), el medidor S y la barra inferior como en la pantalla que hay debajo.
  Quien llama aparece al cabo de unos 0.7 s. Los nombres proceden de los contactos, de la base de datos de ID DMR o del talker alias de quien llama.
- Las llamadas pasan a Últimas llamadas. **SK2** vuelve a llamar al grupo de llamada recién escuchado (en una llamada privada: a quien llamaba).
- En canales DMR y P25, la pantalla de canal muestra los dos últimos corresponsales de Últimas llamadas de ese mismo protocolo (indicativo y nombre, cuánto tiempo ha pasado y el grupo de llamada o `PC` de cada llamada). Quien llama aparece allí al cabo de unos 0.7 s. Opciones de pantalla → **Corresponsales recientes** desactiva el bloque (está activado por defecto); los canales FM, AM, USB, LSB y NXDN nunca lo muestran.
- FM: audio cuando se abre el squelch; ▶ ◀ cambian el squelch, que se muestra un momento en pantalla. 0 % significa siempre abierto (se oye el ruido); un tono de recepción sigue aplicándose. El squelch cambiado en un canal es temporal (vuelve al del canal al cambiar de canal, pasar al VFO o apagar); en un VFO se conserva. Un canal sin squelch propio usa el squelch predeterminado de la banda de Opciones de radio.

---

## 6. Transmisión

Mantén pulsado el **PTT** para transmitir y suéltalo para terminar. La pantalla de transmisión (no hay captura en este manual):

- La barra de estado se pone roja y el icono de transmisión sustituye a las barras de señal (en DMR, el timeslot y el código de color siguen como antes);
- Área principal: a quién se llama ("Llamada de grupo" y el grupo de llamada, o la zona y el canal / VFO), el canal y la frecuencia, un temporizador grande (con tiempo de transmisión: el tiempo restante y una barra, ámbar al final) y un medidor de nivel de micrófono de 8 segmentos;
- Repetidores: "Despertando el repetidor" mientras se despierta y "Sin repetidor" si no responde;
- Cuando la radio no puede transmitir (fuera de banda, canal solo RX, tiempo agotado, sin repetidor), el motivo permanece en pantalla hasta que se suelta el PTT.

Durante la transmisión:

- **FM**: **SK2** envía el tono de 1750 Hz para repetidores; los dígitos envían DTMF;
- Los tonos de inicio / fin, MDC1200 y la eliminación de cola se ajustan en Opciones de sonido → Tonos TX FM;
- **VOX**: Opciones de sonido → Umbral VOX (0 = desactivado) y Cola VOX;
- **Bloqueo del PTT (PTT latch)** (Opciones de radio): la transmisión continúa después de soltar el PTT; otra pulsación del PTT (o la tecla roja) la termina. Solo en canales con tiempo de transmisión (TOT), para que nunca se transmita sin fin, y el tiempo de transmisión la detiene. No funciona con VOX.

---

## 7. Escaneo

<img src="manual/en/scan.png" alt="Escaneo en VFO">

- **SK1 + ▲** escanea hacia arriba y **SK1 + ▼** hacia abajo. En modo canal se escanea la zona (se omiten los canales con Omitir zona; en Todos los canales, los que tienen Omitir todo); en el VFO, entre los límites de escaneo (sin límites: toda la banda). La barra de estado muestra el icono de escaneo.
- Mientras escanea: **▲** continúa enseguida; **◀** invierte el sentido; al detenerse en una señal, **\*** excluye ese canal / esa frecuencia del escaneo: con una **pulsación corta** (un clic) hasta que se apague la radio (eliminación temporal, hasta 64), y con una **pulsación larga** (un tono de confirmación) de forma permanente: un canal recibe Omitir zona (Omitir todo en Todos los canales) en el codeplug y una frecuencia VFO se conserva en la radio (hasta 32). El escaneo continúa y muestra cuántas exclusiones hay. **PTT** detiene el escaneo y transmite; **cualquier otra tecla** lo detiene.
- **Bloqueo de escaneo** en el menú rápido del canal o del VFO (Activado / Desactivado, con ◀ ▶ o la perilla) actúa sobre el canal o la frecuencia actual: Activado lo excluye para siempre (también si un escaneo en modo Detener terminó en él) y Desactivado lo reincorpora al escaneo, sea cual sea el motivo de la exclusión.
- Menú principal → **Bloqueos de escaneo** los enumera todos, con el tipo a la derecha: Temp (hasta apagar), Guardado (una frecuencia VFO), Omitir zona / Omitir todo (un canal, del codeplug: también los fijados en el CPS o en los detalles del canal). La tecla de menú sobre una fila lo desbloquea; la última fila los desbloquea todos.
- Opciones de radio: Retardo de escaneo (cuánto permanece), Tiempo de escaneo (el tiempo en cada canal / frecuencia), Modo de escaneo (Retener / Pausa / Detener) y Escaneo al encender.
- Los canales DMR, P25 y NXDN requieren al menos 50 ms cada uno; cuando la intensidad de señal sube sobre el ruido, el escaneo espera hasta 0.4 s la sincronización DMR (en P25, una unidad de datos) y luego hasta 3 s el audio, de modo que también se detiene a mitad de una llamada.

---

## 8. Doble escucha (Dual Watch)

<img src="manual/en/dual-watch.png" alt="Doble escucha">

Dos vías vigiladas a la vez, cada una **cualquier canal o VFO A / B** (ambas pueden ser la misma). La doble escucha es la pantalla de inicio con una vía más vigilada: la **vía seleccionada** es el canal o VFO de la pantalla de inicio y las teclas funcionan como allí.

- **Activarla**: Doble escucha, el primer elemento del menú del canal o del VFO (tecla de menú): ◀ ▶ o la perilla hasta Activado y después la tecla de menú (OK). El canal / VFO en uso pasa a ser la vía seleccionada, arriba; la otra vía es la de la última vez (la primera vez, VFO A, o VFO B si el VFO A está en uso).
- **Seleccionar**: ▲ / ▼ eligen la vía superior / inferior, que lleva la etiqueta `PTT`; la pantalla de inicio también pasa a ella.
- **Cambiar la vía seleccionada** como en la pantalla de canal / VFO: la perilla avanza por canales o frecuencias (en un VFO, SK2 + ▲ ▼ eligen recepción o transmisión; la que cambia lleva un ^ verde o rojo bajo los dígitos cuyo paso cambia, como en la pantalla del VFO); los dígitos introducen un número de canal o una frecuencia; ◀ ▶ ajustan el grupo de llamada o el squelch; SK2 + ◀ ▶ la potencia; \*, # y las combinaciones con SK1 / SK2 como allí; la tecla de retorno conmuta entre canal y VFO (manteniéndola: VFO A ↔ B). Para poner otro canal o VFO en una vía, selecciónala y cámbialo allí.
- Ambas vías iguales: se muestran los dos paneles, iguales, y se vigila una sola vía; un cambio aparece en ambas.
- Las vías se vigilan por turnos; una vía con señal se mantiene mientras dura la señal y un momento después (para la respuesta).
- Cada vía muestra: número de canal o VFO, modo y potencia; el nombre en grande; las frecuencias de recepción y transmisión; el timeslot y el grupo de llamada, o el tono.
- Una vía con señal: una barra verde a su izquierda y su medidor S en la última línea. En una llamada DMR, el indicativo de quien llama sustituye al nombre (su ID si no se conoce), el ID pasa arriba a la derecha y el nombre de la vía a la izquierda de la cabecera.
- **Transmitir**: en la vía seleccionada; dentro de los 10 s posteriores a una señal en la otra vía, el PTT responde en esa vía (la etiqueta `PTT` está entonces allí).
- Barra inferior: Menú a la izquierda; a la derecha, adónde va la tecla de retorno (VFO o Canal), Cerrar mientras se mantiene SK2.
- **Desactivarla**: **SK2 + tecla de retorno**, o Doble escucha (el primer elemento) en el menú de la vía seleccionada (tecla de menú); iniciar un escaneo (SK1 + ▲ ▼) también la desactiva. Al desactivarla: vuelve a la pantalla de inicio de la vía seleccionada. Mantener la tecla de menú abre el menú principal. Se conserva al apagar.

---

## 9. Contactos y a quién llamamos

### Introducir un grupo de llamada / una llamada privada (#)

<img src="manual/en/number-entry.png" alt="Introducción de números">

- **#** en una pantalla principal. **#** alterna TG → PC → Llamada a todos → contacto; ▲ ▼ suman / restan 1.
- La tecla de menú lo acepta: un TG, una PC o la Llamada a todos (16777215, nada que escribir) sustituyen temporalmente al contacto del canal (en un canal: hasta cambiar de canal, pasar al VFO o apagar); un contacto también aporta su timeslot. Tu propio ID DMR se ajusta en Ajustes (ID DMR de usuario), no aquí.
- En FM, # sirve para introducir DTMF: los dígitos, * y # escriben el código, ◀ borra y la tecla de menú lo envía. Su ritmo (dígitos por segundo, retardo antes del primero...) se ajusta en el CPS: Ajustes de radio, DTMF; 5 dígitos por segundo si el codeplug no tiene ninguno.

### Lista de contactos (SK2 + #)

<img src="manual/en/contact-quicklist.png" alt="Lista rápida de contactos">

SK2 + # en una pantalla principal: elige uno y pulsa la tecla de menú; pasa a ser de inmediato el destino de transmisión.

### Menú principal → Contactos

<img src="manual/en/contacts-menu.png" alt="Contactos"> <img src="manual/en/contact-list.png" alt="Lista de grupos de llamada"> <img src="manual/en/new-contact.png" alt="Nuevo contacto">

- **Contactos DMR**: un tipo de llamada cada vez, **#** lo cambia (grupo / privada / llamada a todos). La tecla de menú abre las acciones: Seleccionar TX, Editar contacto, Eliminar contacto (eliminar pide confirmación; un grupo de llamada usado por una lista de grupos RX no puede eliminarse).
- **Contactos DTMF de FM**: números DTMF para FM.
- **Nuevo contacto**: nombre (letras en las teclas numéricas), número, tipo y timeslot; la tecla de menú lo guarda.

---

## 10. El menú principal

**Mantén pulsada la tecla de menú** en una pantalla principal.

<img src="manual/en/main-menu.png" alt="Menú principal"> <img src="manual/en/main-menu-2.png" alt="Menú principal 2">

### Zona

<img src="manual/en/zones.png" alt="Zonas">

Elige la zona; "Todos los canales" incluye todos los canales del codeplug.

También puedes añadir un canal que ya esté en el codeplug a una zona desde la radio: selecciónalo y usa Menú rápido → Añadir a zona, y elige la zona. Guardar un VFO con VFO --> Nuevo canal añade el canal nuevo a la zona en uso. Los canales siempre se añaden al final; para renombrar zonas o reordenar canales sigue haciendo falta el CPS.

### RSSI

<img src="manual/en/rssi.png" alt="RSSI">

dBm (en grande), medidor S, frecuencia y modo. \* muestra también las lecturas en bruto de señal y ruido.

### Radio FM (SK1)

<img src="manual/en/fm-radio.png" alt="Radio FM">

Difusión de 87 a 108 MHz, con nombre y texto de estación RDS y estéreo en la barra de estado.

- Perilla o ◀ ▶: pasos de 100 kHz; **#** / **\***: buscar hacia arriba / abajo; dígitos: una frecuencia (`999` = 99.9 MHz, `1071` = 107.1 MHz);
- Tecla de menú: squelch activado / desactivado (silencia cuando no hay estación);
- Tecla de retorno, SK1 o PTT: salir (y apagar el receptor). La frecuencia y el squelch se conservan; si se apagó en esta pantalla, la radio arranca de nuevo en ella.

### Información del firmware

<img src="manual/en/firmware-info.png" alt="Información del firmware">

Versión (commit de git), fecha y hora de compilación, chip, modelo y créditos.

### Últimas llamadas

<img src="manual/en/last-heard.png" alt="Últimas llamadas">

Dos líneas por llamada: quien llama (indicativo y nombre, o ID), el grupo de llamada y el timeslot, y cuánto tiempo ha pasado a la derecha. ▲ ▼ se mueven (SK2 + ▲ ▼: primera / última); la tecla de menú transmite a ese grupo de llamada desde ahora (SK2 + tecla de menú: una llamada privada a quien llamaba); **#** mantenido borra la lista.

### Mensajes

Menú principal → **Mensajes** (con el número de mensajes sin leer): **Bandeja de entrada**, **Bandeja de salida**, **Escribir mensaje**, **Textos rápidos**. Cada bandeja guarda 32 mensajes; cuando se llena, se sustituye el más antiguo. Un canal DMR envía mensajes DMR y un canal M17, mensajes M17; los demás modos no pueden enviar ("Se necesita un canal DMR o M17"), pero todos pueden recibir.

**Bandeja de entrada / Bandeja de salida**: dos líneas por mensaje: quién (indicativo o ID; un grupo de llamada como TG) y cuándo (en la bandeja de salida, su estado: Enviando / Enviado / Entregado / No enviado), y luego el comienzo del texto; los no leídos llevan el icono de sobre. ▲ ▼ seleccionan y la tecla izquierda lee.

**Lectura**: quién como título, el modo, el ID y cuándo debajo, el texto con ajuste de línea y ▲ ▼ para desplazarse. La tecla izquierda **responde** en la bandeja de entrada (a la misma radio o grupo de llamada) y **envía de nuevo** en la bandeja de salida (tal cual, en el canal actual).

**Eliminación**: mantén **SK2**: la tecla blanda izquierda se convierte en **Eliminar**; pulsa la tecla izquierda para borrar, tras confirmar. Al leer, borra ese mensaje; en la lista de entrada o salida, borra el seleccionado sin abrirlo. La página Mensajes del CPS borra muchos a la vez.

**Escritura**:

- La primera fila es **Para**: en DMR, el ID se escribe con los dígitos, **#** conmuta entre grupo de llamada (TG) y mensaje privado, ◀ borra un dígito; empieza con el destino de transmisión del canal. En M17, un indicativo; vacío envía a todos.
- Debajo está el texto: los dígitos escriben letras y números (varias pulsaciones), **\*** símbolos, **#** inserta un texto rápido; ◀ ▶ mueven el cursor, **SK2 + ◀** borra el carácter anterior, **SK2 + ▶** inserta un espacio y ◀ / ▶ mantenidos van al principio / final. El título cuenta los caracteres (140 como máximo).
- ▲ ▼ se mueven entre Para y el texto; la tecla izquierda envía. El resultado aparece como aviso arriba y en la bandeja de salida.

**Textos rápidos**: se escriben con la página Mensajes del CPS (en cualquier idioma). Elige uno en el menú para empezar un mensaje nuevo con él; mientras escribes, **#** lo inserta en el cursor.

**Un mensaje nuevo** muestra un aviso con sonido: la tecla izquierda lo lee y la derecha cierra el aviso. La barra de estado muestra el número de mensajes sin leer.

**Formato de SMS DMR** (Opciones → Opciones de radio): **Motorola** (TMS, el predeterminado; la otra radio lo confirma y la bandeja de salida muestra Entregado), **Hytera** o **DMR** (el de AnyTone). Se reciben mensajes en cualquiera de los tres formatos.

### Información de la radio

<img src="manual/en/radio-info.png" alt="Información de la radio">

Batería, hora, fecha, ubicación (localizador Maidenhead), gráfico de batería y tiempo de actividad. La tecla de menú sobre la hora, la fecha o la ubicación abre su página para escribirlos con los dígitos (la tecla de menú fija el valor; en la página de ubicación, ▲ ▼ eligen N / S y SK2 + ▲ ▼ E / O). El gráfico de batería tiene un punto cada 40 s (de 6.4 a 8.2 V).

### Satélite

<img src="manual/en/satellite.png" alt="Satélite">

Necesita **la hora y tu ubicación** (Información de la radio o el GPS) y **los elementos keplerianos (keps) de los satélites escritos por el CPS**. Entonces: los próximos pases de todos los satélites; abre uno para ver el pase (traza polar, acimut / elevación) y las frecuencias corregidas por Doppler (la tecla de menú conmuta voz / APRS / otros). La pantalla del pase sintoniza la radio con la corrección Doppler y el PTT transmite en la frecuencia corregida de ese instante. En las frecuencias **APRS**, el PTT envía una baliza APRS por el digirrepetidor del satélite en lugar de voz (como OpenGD77): usa la configuración APRS **con el mismo nombre que el satélite** (una llamada ISS con la ruta RS0ISS, SONATE-2 con DP0SNX...), creada en la página APRS del CPS, y la posición de las opciones APRS (el GPS o la fija). Si no hay una configuración con ese nombre o no hay posición: tono de error. Sin keps: "Lista vacía: carga los keps con el CPS".

### GPS

<img src="manual/en/gps.png" alt="GPS">

Vista del cielo (GPS en azul, BeiDou en naranja, rellenos cuando se usan), barras de señal de los satélites, latitud y longitud, satélites, altitud y hora UTC y local. **La tecla de menú enciende / apaga el GPS.** Con fijación, el reloj se ajusta según el GPS; APRS y la pantalla de satélite pueden usar la ubicación del GPS.

---

## 11. Opciones

Menú principal → Opciones. En todas las listas de ajustes: ▲ ▼ eligen, **◀ ▶ (o la perilla) cambian el valor**, la tecla de menú abre una sublista o ejecuta una acción (no cambia un valor; "Seleccionar" indica dónde hace algo) y la tecla de retorno vuelve atrás. Los ajustes se aplican enseguida y se guardan al apagar. **El CPS no lee ni escribe estos ajustes.**

<img src="manual/en/options.png" alt="Opciones">

### Opciones generales

<img src="manual/en/general-options.png" alt="Opciones generales"> <img src="manual/en/general-options-2.png" alt="Opciones generales 2">

| Fila | |
|---|---|
| Puls. larga / Repet. tecla | Duración de la pulsación larga; intervalo de repetición de una tecla mantenida |
| Bloqueo automático | Bloquea el teclado y el PTT tras este tiempo sin uso (Desactivado / minutos) |
| PIN de bloqueo / PIN de encendido / Cambiar PIN | Ver [PINes](#pines) |
| Punto de acceso (Hotspot) | Desactivado / MMDVM / BlueDV (ver [13](#13-cps-punto-de-acceso-hotspot-y-actualización-de-firmware)) |
| Cal. batería | Corrección de la tensión de batería mostrada (±0.5 V) |
| Nivel Eco | Cuánto ahorra energía el receptor |
| Encendido seguro | Reservado para el futuro: sin efecto en este firmware |
| Apagado automático / APO con RF | Apaga la radio tras este tiempo sin uso; con el segundo activado, una señal recibida cuenta como uso |
| Sat | Reservado para el futuro (Manual / Auto): aún sin efecto |
| GPS | Desactivado / Activado / NMEA (frases NMEA por el cable de programación) |
| Conservar posición de menús | Activado: los menús se abren donde se dejaron, también tras apagar (desactivado: solo hasta apagar) |
| ID DMR de usuario | Tu ID DMR; la tecla de menú abre la introducción numérica |
| ID NXDN | Tu ID NXDN (de 1 a 65535); la tecla de menú abre la introducción numérica, 0 lo borra; sin fijar: "(ID DMR)", se usa el ID DMR |

### Opciones de radio

<img src="manual/en/radio-options.png" alt="Opciones de radio"> <img src="manual/en/radio-options-2.png" alt="Opciones de radio 2"> <img src="manual/en/radio-options-3.png" alt="Opciones de radio 3">

| Fila | |
|---|---|
| Límites de banda | Desactivado / Activado (bandas de aficionados) / CPS (tal como se fijó en el CPS) |
| Tiempo de filtro | Tras oír un grupo de llamada DMR, solo se oye ese durante este tiempo |
| Retardo de escaneo, Tiempo de escaneo, Modo de escaneo, Escaneo al encender | Ver [7](#7-escaneo) |
| Pantalla de inicio | Pantalla y melodía de arranque al encender (desactivada por defecto: va directo a la pantalla principal) |
| Squelch VHF / 220 / UHF | Squelch predeterminado de los canales de cada banda |
| Bloqueo del PTT (PTT latch) | Una pulsación del PTT empieza a transmitir y otra lo detiene; requiere el TOT del canal |
| Permitir PC | Desactivado / Activado / PTT (al oír una llamada privada, el PTT responde) |
| Potencia por defecto | Potencia de un canal nuevo y de un VFO usado por primera vez (cada uno conserva después la suya), y de los canales antiguos ajustados a "radio" |
| Potencia a todos | Aplica la potencia por defecto a todos los canales y a los VFO A / B (pide confirmación) |
| Potencia de usuario | Excitatrice del nivel "usuario" (+W-), de 0 a 4100 (pasos de 10 con SK2 mantenido) |
| CRC DMR | Desactivado: se ignoran los errores de CRC de los datos DMR |
| Formato de SMS DMR | Formato en que se envían los mensajes DMR, ver [Mensajes](#mensajes) |

Los repetidores RAS requieren `DMR crc = Off`: su CRC de LC se calcula con una clave secreta, de modo que la comprobación estándar falla a propósito. La FEC sigue funcionando; solo se omite la comprobación CRC final.

Los niveles de potencia son: 50mW, 500mW, 1W, 2W, 3W, 4W, 5W, 7W, 10W y +W-. 1W / 4W / 10W son las calibraciones de fábrica de los niveles originales Bajo / Medio / Alto; los demás se estiman a partir de ellas, no se miden. Cada canal, el VFO A y el VFO B tienen su propia potencia: SK2 + ▶ ◀ cambia la que está en uso; en un VFO se conserva y en un canal es temporal (los detalles del canal la cambian para siempre).

### Opciones de pantalla

<img src="manual/en/display-options.png" alt="Opciones de pantalla"> <img src="manual/en/display-options-2.png" alt="Opciones de pantalla 2">

Brillo (diurno), brillo nocturno, brillo mínimo (la iluminación cuando está "apagada"); Modo (Auto / Squelch / Manual / Botones), Tiempo de espera; Noche automática; LED; Zona horaria (una hora por paso, un cuarto de hora con SK2 mantenido); hora en UTC u hora local; Lugar de quien llama (la ciudad y el estado de un corresponsal DMR en la pantalla de recepción; el país siempre se muestra); Corresponsales recientes (los dos últimos corresponsales bajo la línea del grupo de llamada en un canal DMR o P25, activado por defecto); Ocultar freq (la pantalla de canal muestra el nombre del canal y el resto del panel, sin las frecuencias RX / TX; el VFO sigue mostrando su frecuencia); Tema (toda la apariencia, colores y franjas):

| Tema | |
|---|---|
| Auto (por defecto) | Tema claro del amanecer al atardecer y oscuro por la noche. Usa una fijación GPS o la ubicación guardada. Sin ubicación, el período diurno es de 07:00 a 19:00 en hora local. Sin un reloj válido, el tema es oscuro. Noche automática usa el mismo período nocturno para el brillo de la iluminación |
| Deep sea | Oscuro: azul marino, una franja azul mar y cian para lo seleccionado |
| Sunlight | Claro, para exteriores: texto negro y todas las capas suficientemente oscuras para la luz intensa |
| Clear sky | Claro: blanco, una franja azul real y naranja para lo seleccionado |
| Graphite | Oscuro: grafito y naranja |
| Night amber | Oscuro: ámbar sobre negro, como el equipo de visión nocturna |
| High contrast | Claro: negro sobre blanco, una franja negra y amarillo para lo seleccionado |

En Opciones de pantalla, activa Zona horaria automática y selecciona Hora local para mostrar la hora local incluido el horario de verano. La radio usa una fijación GPS o la ubicación guardada. La base de datos incorporada cubre 2026–2040. El ajuste manual de Zona horaria se aplica si la ubicación no tiene coincidencia o la fecha queda fuera de ese intervalo.

<img src="manual/themes.png" alt="Los seis temas">

Al aire libre, usa un tema claro y sube el brillo: un fondo oscuro no se ve con luz diurna. Los temas nuevos son un archivo cada uno en el código fuente (`src/graphics/themes/`).

### Opciones de sonido

<img src="manual/en/sound-options.png" alt="Opciones de sonido"> <img src="manual/en/sound-options-2.png" alt="Opciones de sonido 2">

| Fila | |
|---|---|
| Pitido de tiempo | Segundos antes del tiempo de transmisión en que empieza el aviso |
| Vol. pitido | Volumen de los pitidos de tecla y demás pitidos |
| Pitido DMR | Pitidos de inicio / fin de transmisión DMR |
| Pitido RX | Pitidos al recibir: Ninguno / Portadora (cuando termina) / Corresponsal (cuando termina un corresponsal DMR) / Corresponsal+inicio (también cuando empieza) / Ambos (portadora y corresponsal) / Todos |
| Tonos TX FM | Tonos de transmisión en FM (abajo) |
| Mic DMR / Mic FM | Ganancia del micrófono de cada modo |
| Umbral VOX / Cola VOX | VOX: 0 = desactivado, cuanto menor más sensible; cuánto sigue transmitiendo después de que dejes de hablar |
| Aviso | Silencioso (sin pitidos de tecla ni de aviso) / Pitido / Sin teclas (pitidos de tecla desactivados, los avisos siguen pitando); aún no hay avisos de voz |
| AGC de RX DMR | Ganancia automática de la recepción DMR (desactivado / 0 – 21 dB) |

<img src="manual/en/fm-tx-tones.png" alt="Tonos TX FM">

**Tonos TX FM**: Inicio aire / Fin aire (se envían por el aire, la otra estación los oye), Nivel aire; Inicio local / Fin local (solo en tu altavoz), Vol. local; MDC1200 PTT ID (inicio / fin / ambos); Eliminación de cola (Desactivado / Fase 240° / 55Hz).

### Configuración de teclas

Ver [12](#12-bloqueo-teclas-rápidas-y-configuración-de-teclas).

### Idioma

La tecla de menú o ◀ ▶ en Opciones → Idioma cambia el idioma: el inglés (integrado) y los idiomas escritos en la radio con la página Languages del CPS de OpenDMR (de [opendmr-languages](https://github.com/va3bpf/opendmr-languages), ver la sección 5 de la guía de instalación). La fila se llama Language en todos los idiomas, para que puedas encontrarla incluso en uno que no entiendas. Si la fuente de un idioma no está en la radio, su texto aparece como "??" y el menú muestra su nombre en inglés.

### Calibración

<img src="manual/en/calibration.png" alt="Calibración">

Solo lectura: la tabla de calibración de fábrica (ajuste del oscilador, nivel de recepción y valores de potencia para cada frecuencia). **Este firmware nunca modifica la calibración de fábrica.**

La primera fila indica de dónde procede la calibración:

- Una dirección (p. ej. 0x0C0000): el sector de calibración original. El firmware también conserva una copia en su propia área.
- **Copia**: el sector original ya no está (otro firmware o herramienta lo sobrescribió); se usa la copia guardada antes.
- **Predeterminada**: no existen ni el sector original ni una copia; se usa una tabla genérica (promedio de dos radios, con la menor potencia de las dos). Los modos digitales transmiten y reciben, pero la frecuencia y la potencia no son las propias de esta radio.

Cuando el sector original vuelve (por ejemplo, al reescribir una copia de seguridad), se vuelve a usar a partir del siguiente arranque.

### Opciones APRS

<img src="manual/en/aprs-options.png" alt="Opciones APRS"> <img src="manual/en/aprs-options-2.png" alt="Opciones APRS 2">

- Modo: Desactivado / Manual (SK1 + 3 envía una) / PTT (tras cada transmisión) / Auto (según el intervalo, con decaimiento) / Inteligente (SmartBeaconing);
- Ubicación: la posición fija de la configuración APRS del canal, o el GPS;
- Intervalo, Decaimiento, Compresión; para Inteligente: Velocidad lenta / rápida, Umbral de velocidad bajo / alto, Ángulo / Pendiente / Tiempo de giro.
- SK1 + 1 activa / desactiva APRS en cualquier momento. Las balizas se envían como AFSK (1200 baudios) en FM.
- Una burbuja en el centro de la pantalla, sobre cualquier pantalla, muestra la baliza: una manual (SK1 + 3, Enviar ahora del menú), la del modo PTT y la de la pantalla de satélite muestran "APRS Enviando..." y luego "APRS Enviado", o "Canal ocupado, no enviada", "No enviada", "Sin fijación"; las balizas Auto e Inteligente solo muestran "APRS Enviado" (un canal ocupado se reintenta una y otra vez, sin mostrarlo cada vez). La burbuja se cierra al cabo de unos segundos o con cualquier tecla (esa pulsación solo la cierra; el PTT sigue transmitiendo).
- La "Frecuencia de TX de baliza" de la configuración APRS (en el CPS) es la frecuencia en que se envía la baliza, en todos los modos salvo PTT (la baliza sale en el canal tras cada transmisión). Un canal se apunta a enviar balizas al nombrar una configuración: uno sin ella nunca emite balizas, y un canal de solo recepción tampoco. Sin frecuencia de baliza, un canal FM emite en su propia frecuencia; un canal DMR, P25, NXDN, AM o USB nunca emite. El modo PTT solo emite balizas en canales FM. El editor de canales de la radio ofrece la configuración APRS solo en canales FM; en un canal DMR, P25 o NXDN solo puede fijarse con el CPS. Mientras sale la baliza, la radio sintoniza FM en esa frecuencia para la trama y vuelve: el canal que habías elegido queda como estaba, y una llamada en curso aplaza la baliza a la siguiente ronda.
- "Transmitir QSY" (en la configuración APRS, en el CPS): el comentario de la baliza empieza por la frecuencia de voz del canal, su tono de TX y su desplazamiento, p. ej. "146.520MHz T100 +000" (Toff: sin tono; en minúsculas en un canal estrecho), que aprs.fi y las radios APRS interpretan como la frecuencia en la que llamarte.
- Enviar por: **AFSK** (por defecto, la baliza FM descrita) / **DMR** / **Ambos**. DMR: en un canal DMR la posición se envía a una pasarela APRS como informe de datos LRRP, sin cambiar de frecuencia, en el timeslot y el código de color propios del canal; antes espera un canal libre (2 s como máximo) y un PTT pulsado mientras se envía espera a que termine y después sale la voz. La radio necesita su ID DMR. Ambos: cada vía que el canal permita; en un canal DMR con frecuencia de baliza, primero sale la baliza AFSK y luego el informe LRRP.
- Pasarela: el ID DMR de la pasarela que recibe los informes LRRP, 222999 por defecto (la pasarela APRS de BrandMeister); la tecla de menú abre la introducción numérica.
- Enviar por y la pasarela se guardan en la radio, no en los ajustes del CPS. El envío por DMR sigue siendo experimental: todavía no se ha confirmado que una pasarela descodifique el informe.

---

## 12. Bloqueo, teclas rápidas y configuración de teclas

### Bloqueo del teclado

- En el menú principal, **\*** bloquea el teclado y **#** bloquea el PTT (otra vez: desbloquea el PTT); la radio vuelve al inicio.
- En una pantalla principal, **SK1 + #** también bloquea el teclado; **SK1 + #** de nuevo mientras está bloqueado lo desbloquea. Configuración de teclas tiene Bloquear y Desbloquear como dos filas, cada una asignable a otras teclas (ambas son SK1 + # por defecto).
- Bloquear y desbloquear muestran una burbuja (candado cerrado / abierto); mientras está bloqueado, un candado ámbar permanece en la barra de estado. Si se pulsa una tecla estando bloqueado, vuelve a aparecer "Bloqueado, SK1 + # para desbloquear" (SK2 + \* del firmware original no puede pulsarse en el DM-32: mantener SK2 oculta las teclas 1, 4, 7 y \*). Con solo el teclado bloqueado, el PTT sigue transmitiendo.
- Opciones generales → Bloqueo automático: bloquea el teclado y el PTT tras un tiempo sin uso.
- Mientras se usa el cable (CPS, actualización de firmware) la radio no se bloquea, y el tiempo de bloqueo automático vuelve a contar después.

### PINes

Ambos están desactivados por defecto; Opciones generales → **PIN de bloqueo** y **PIN de encendido** los activan (el primero pide un PIN nuevo de 4 a 6 dígitos, dos veces), y **Cambiar PIN** fija otro (para ambos).

- **PIN de bloqueo**: un bloqueo (manual o automático) también bloquea el PTT y muestra la pantalla de bloqueo (la hora, nada del canal); cualquier tecla pide el PIN (un dígito cuenta como el primero). La recepción continúa; el VOX no transmite. La radio también arranca bloqueada.
- **PIN de encendido**: la radio pide el PIN al arrancar, con el receptor apagado; nada más funciona hasta introducirlo.
- Mientras la radio espera el PIN o está bloqueada con el PIN de bloqueo, el cable no responde: ni CPS, ni actualización de firmware, ni hotspot. El CPS no puede cambiar los PIN y una actualización de firmware los conserva.
- Cinco PIN erróneos seguidos: espera 30 s antes del siguiente intento.
- **No olvides el PIN.** Un PIN olvidado solo puede borrarse mediante el bootloader del chip: apaga la radio, ejecuta `tools/debug/pin_wipe.py COMx` y enciende la radio (sin pulsar ninguna tecla) en un plazo de 30 s. Solo borra el PIN (el codeplug y los ajustes se conservan); apaga y enciende la radio.
- Los PIN impiden usar la radio, pero no impedir que se lea su memoria flash: el bootloader del chip lee toda la flash para cualquiera que tenga el cable y una herramienta.

### Teclas rápidas (SK2 + dígito)

- Sobre una fila de menú, o sobre un contacto o zona en sus listas, **SK2 + un dígito** lo guarda en esa tecla (con un pitido de confirmación).
- En una pantalla principal, **SK2 + el dígito** abre ese menú / va a esa zona / usa ese contacto.

### Configuración de teclas

<img src="manual/en/key-settings.png" alt="Configuración de teclas"> <img src="manual/en/key-settings-2.png" alt="Configuración de teclas 2"> <img src="manual/en/key-settings-3.png" alt="Configuración de teclas 3">

Una fila por acción con sus teclas (los valores por defecto: [1](#atajos-en-las-pantallas-principales-por-defecto)); una pulsación larga se muestra como `long` detrás de las teclas (`SK2+Right long`).

- La tecla de menú sobre una fila y después las teclas nuevas: SK1 / SK2 mantenidos con otra tecla, pulsación corta o larga, o SK1 o SK2 solos (solo corta: si se mantienen mucho tiempo solos pitan error y conservan las teclas anteriores). Una pulsación larga actúa al cumplirse el tiempo Puls. larga, aún con la tecla mantenida. La tecla de retorno conserva las teclas anteriores.
- La tecla de menú, la tecla de retorno y el PTT no pueden asignarse; ▲ ▼ y los dígitos solo con una tecla lateral.
- Las teclas que pertenecían a otra acción se le quitan a esta (se muestra).
- La última fila restablece los valores por defecto. Se guarda al salir de la pantalla.

---

## 13. CPS, punto de acceso (hotspot) y actualización de firmware

### Escribir el codeplug (CPS)

El CPS de OpenGD77 (descárgalo de <https://www.opengd77.com/>: ver la [guía de instalación](https://github.com/va3bpf/opendmr-languages/blob/main/docs/installation.es.md)), con Tipo de radio **DM32/UV008**. Mientras lee o escribe, la radio muestra qué parte está tratando (canales, zonas, contactos, ...) y el progreso. El CPS no lee ni escribe los ajustes de la radio.

Escribe: canales, zonas, contactos, listas de TG, contactos DTMF, configuraciones APRS, keps de satélites y la base de datos de ID DMR (para los nombres de quienes llaman).

### Base de datos de ID DMR con lugares

OpenDMR también lee una base de datos propia con el indicativo, nombre, ciudad, estado y país de cada corresponsal (de la lista de RadioID: unos 317 000 ID en 3.5 MB). Se escribe con el cable de programación, desde un ordenador con Python 3 y pyserial:

```
py tools\ids\id_db.py build                  (descarga la lista de RadioID y la empaqueta: ids.bin)
py tools\ids\id_db.py write COM6             (radio encendida y cable conectado)
```

`build --countries "Canada,United States"` conserva solo esos países (más pequeña y se escribe más rápido). La primera escritura tarda unos 3 minutos (el cable llega hasta 750 000 baudios; usa `--baud 250000` o similar si el cable no es fiable); volver a escribir una lista más reciente solo envía las partes cambiadas. Mientras está presente, se usa en lugar de la base de datos del CPS; la lista de RadioID no incluye apellidos.

### Hotspot DMR (MMDVM)

1. Opciones generales → Punto de acceso (Hotspot): **MMDVM** o **BlueDV**;
2. Conecta el cable de programación y ejecuta MMDVMHost (o BlueDV) en el ordenador con el puerto serie del cable;
3. Cuando el ordenador empieza a hablar MMDVM, la radio muestra la pantalla del hotspot: las llamadas entrantes y salientes o la dirección IP del host, la frecuencia y la potencia.

Simplex (DMO); la frecuencia, el código de color y la potencia los fija el host. El hotspot termina cuando MMDVMHost lleva 20 s sin respuesta; con BlueDV, con la tecla de retorno. El CPS funciona mientras el hotspot está activo.

### Actualización de firmware

Con OpenDMR en funcionamiento y el cable conectado: `python tools\debug\fw_update.py`. Solo se escriben los sectores cambiados (unos 35 s), la pantalla muestra el progreso y la radio se reinicia al terminar. Para la primera instalación y el retorno al firmware original, consulta el README.

---

## 14. Limitaciones actuales

- Sin avisos de voz (la radio no tiene datos de voz).
- La calibración es de solo lectura: no pueden cambiarse la potencia ni el oscilador.
- Encendido seguro y Sat (Manual / Auto) todavía no tienen efecto.
- P25: solo llamadas de grupo simplex en claro; problemas conocidos en [docs/p25.md](p25.md), sección 6.
- NXDN: solo NXDN48 simplex en claro (sin NXDN96, troncalización ni cifrado); quien llama se muestra como su ID; aún no hay base de datos de ID NXDN a indicativos.
- M17: solo voz simplex y mensajes de texto (sin otros paquetes de datos, sin cifrado), siempre a ALL; la voz suena más apagada que en DMR / NXDN (Codec 2 3200).
- YSF: solo voz simplex DN (V/D modo 2), siempre a ALL; VW (tasa completa) se muestra pero no se reproduce; sin Wires-X, GPS, imágenes ni otros datos.
- Aún no probado por completo al aire: el CW ID del hotspot, los pases de satélite, el talkaround y el orden por distancia.
