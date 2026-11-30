# Tabla de calibración de fábrica

Español: [factory-calibration.es.md](factory-calibration.es.md) · 中文：[factory-calibration.md](factory-calibration.md).

El fabricante ajusta cada radio en la línea de producción con el **Test Mode** de CPS (la ventana oculta de calibración de fábrica) y escribe el resultado en un sector de 4 KB de la Flash de datos (25Q128).
Este firmware no escribe ese sector (`services/factory_cal.c`; el menú «Calibración» solo lo muestra) y únicamente guarda una copia en su propia ventana (véase «Copia y tabla por defecto» más abajo).

El layout siguiente se dedujo el 2026-11-11 con la radio verde: se regrabó el firmware original DM32.01.L01.048, se leyó el Test Mode y se buscó el valor de cada fila en la copia de seguridad del sector de esa radio
(cada fila tenía una sola coincidencia); después se comparó con el sector de la radio naranja (25DM32025845).

## Dónde está el sector

Busca sectores de 4 KB entre 0x1000 y 0xC9000: el último byte es 0x02 y la primera frecuencia de 0x300 / 0x328 cae respectivamente en UHF (380 ~ 480 MHz)
y VHF (130 ~ 180 MHz). Los datos de la tabla de códigos también pueden terminar en 0x02, así que no se puede omitir la comprobación de frecuencias. **La dirección es distinta en cada radio**: verde 0xC0000, naranja
0xAA000. La primera línea del menú «Calibración» muestra la dirección encontrada.

Las direcciones difieren porque el fabricante coloca los datos propios de cada radio (tabla de códigos, canales, zonas, calibración…) en sectores libres alrededor de 0x4A000 ~ 0xC8FFF, un sector de 4 KB por tipo de dato,
reconocidos por el número de tipo del último byte y no por la dirección (el tipo 0x0E también difiere en las dos radios: naranja 0x27000, verde 0x66000); los recursos fijos intercalados (p. ej. la tabla de textos de interfaz
en 0xBC000) son byte a byte idénticos en ambas. Por encima de 0xC9000 están la fuente tipográfica, la imagen de arranque, la fuente china y los avisos de voz del fabricante, idénticos en las dos;
la tabla de calibración no está ahí.

## Copia y tabla por defecto

El sector del fabricante puede ser sobrescrito por otro firmware o por herramientas (issue #142: el menú muestra N/A, FM funciona con normalidad, DMR / P25 tienen portadora pero el interlocutor no los descodifica; sin tabla,
el bias 4FSK se puso a 0xFF y la desviación de frecuencia quedó más de tres veces mayor). Por eso, al arrancar:

1. Si se encuentra el sector del fabricante: se usa y se copia íntegro el sector de 4 KB a la ventana 0x10000 (física 0x710000). Si el contenido ya es el mismo, no se escribe nada.
2. Si no se encuentra: se usa la copia de 0x10000 (el menú muestra «Copia»).
3. Si tampoco hay copia (el último byte no es 0x02 o falla la comprobación de frecuencias): se escribe una tabla por defecto en 0x10000 y se usa (el menú muestra «Por defecto»).

0x10000 es la posición de la calibración en la tabla de códigos de OpenGD77: el firmware descarta los datos que CPS escribe en ese sector (`cable_link.c`, `CPS_CALIBRATION`) y nuestro CPS tampoco lo escribe
(`IGNORED_SECTORS`), así que grabar la tabla de códigos o restaurar la de otra radio no toca la copia. El byte 0xFFE de la copia indica la procedencia: 0xFF es una copia exacta y sin cambios del original del
fabricante (en la tabla del fabricante ese byte vale 0xFF en las dos radios) y `D` es la tabla por defecto. El sector del fabricante tiene siempre prioridad: una vez recuperado, se usa en el siguiente arranque y sobrescribe la copia.

La tabla por defecto solo escribe los campos que se usan; el resto queda a 0xFF: cristal 110, RX 494; 4FSK con el promedio de las dos radios (UHF 77 74 71 68 66, VHF 226 213 199 188 176); potencia, en cada punto, el
menor valor de las dos (coinciden todos con los de la radio naranja); las frecuencias de calibración y los niveles de recepción ya eran idénticos en ambas. Probado el 2026-11-23 en la radio verde: sin tabla del fabricante,
DMR recibe y transmite bien tanto con la copia como con la tabla por defecto y, con la tabla por defecto, P25 también recibe y transmite bien.

## Distribución

Salvo indicación contraria, cada fila tiene 5 bytes, correspondientes a los 5 puntos de calibración de frecuencia (véanse 0x300 / 0x328). La columna «Distinta en cada radio» resulta de comparar la radio verde y la
naranja: **solo los bytes marcados con «Sí» difieren entre las dos**; el resto es byte a byte idéntico y puede considerarse un valor escrito por defecto, sin calibración individual.

| Offset | Longitud | Fila de Test Mode | Valor de la verde | Distinta en cada radio | Este firmware |
|---|---|---|---|---|---|
| 0x000 | 2 | Low Freq(U), BCD little-endian, 0.1 MHz | 400.0 | | No se usa |
| 0x002 | 2 | High Freq(U) | 470.0 | | No se usa |
| 0x00C | 2 | Low Volt, little-endian | 600 | | No se usa |
| 0x00E | 2 | Battery Adjust, little-endian | 636 | | No se usa (este firmware tiene su propia «Calibración de batería») |
| 0x010 | 5 | 4FSK(300) | 48 66 72 202 140 | | No se usa (es la banda de otro modelo) |
| 0x016 | 1 | TX Freq Adjust | 111 | Sí | Se usa: `SIG_CENTER = (v << 24) \| (v << 16)` |
| 0x017 | 5 | **4FSK(400)** | 80 77 74 70 69 | Sí | Se usa: mitad baja de `RF_MOD_BIAS_CTRL` (véase abajo) |
| 0x01C | 5 | Analog Mode(400) | 231 234 228 80 80 | | No se usa |
| 0x027 | 2 | RX Freq Adjust, little-endian | 495 | Sí | Se usa: mitad alta de `RF_MOD_BIAS_CTRL` (véase abajo) |
| 0x030 | 15 | Low / Mid / High Power(300) | 0 37 2 64 0 / … | | No se usa (estos bytes parecen otros datos; CPS solo los muestra por posición) |
| 0x040 | 5 | Low Power(400) | 144 129 108 129 122 | Sí | Se usa: DAC de PA = valor × 16, interpolación lineal entre puntos de frecuencia |
| 0x045 | 5 | Mid Power(400) | 173 158 154 160 156 | Sí | Igual que arriba |
| 0x04A | 5 | High Power(400) | 221 210 250 206 196 | Sí | Igual que arriba |
| 0x050 | 5 | SQ9 Open(300)(W) | 113 110 104 101 103 | | No se usa |
| 0x055 | 5 | SQ1 Open(300)(W) | 23 23 23 24 24 | | No se usa |
| 0x05A | 5 | SQ9 Open(300)(N) | 95 93 85 84 86 | | No se usa |
| 0x05F | 5 | SQ1 Open(300)(N) | 14 19 19 20 20 | | No se usa |
| 0x064 | 5 | SQ9 Open(400)(W) | 100 98 94 92 93 | | No se usa |
| 0x069 | 5 | SQ1 Open(400)(W) | 81 77 75 74 75 | | No se usa |
| 0x06E | 5 | SQ9 Open(400)(N) | 17 20 19 21 20 | | No se usa |
| 0x073 | 5 | SQ1 Open(400)(N) | 19 22 21 23 22 | | No se usa |
| 0x078 | 1 | RSSI 1(U) | 160 | | No se usa |
| 0x079 | 1 | RSSI 4(U) | 170 | | No se usa |
| 0x080 | 5 | SQ9 Open(AM) | 61 61 61 61 61 | | No se usa |
| 0x085 | 5 | SQ1 Open(AM) | 71 71 71 71 71 | | No se usa |
| 0x0A1 | 5 | 4FSK(200) | 46 52 113 130 104 | | No se usa |
| 0x0A6 | 5 | **4FSK(136)** | 240 223 208 197 184 | Sí | Se usa: igual que 4FSK(400) |
| 0x0AB | 5 | Analog Mode(136) | 210 211 213 255 255 | | No se usa |
| 0x0C0 | 1 | RSSI 1(V) | 130 | | No se usa |
| 0x0C1 | 1 | RSSI 4(V) | 131 | | No se usa |
| 0x0D0 | 5 | Low Power(136) | 135 114 125 124 133 | Sí | Se usa: igual que en UHF |
| 0x0D5 | 5 | Mid Power(136) | 165 158 152 155 174 | Sí | Igual que arriba |
| 0x0DA | 5 | High Power(136) | 218 189 189 186 218 | Sí | Igual que arriba |
| 0x0E0 | 5 | SQ9 Open(136)(W) | 113 117 121 120 118 | | No se usa |
| 0x0E5 | 5 | SQ1 Open(136)(W) | 93 97 103 102 100 | | No se usa |
| 0x0EA | 5 | SQ9 Open(136)(N) | 106 109 113 113 109 | | No se usa |
| 0x0EF | 5 | SQ1 Open(136)(N) | 24 28 30 33 35 | | No se usa |
| 0x0F4 | 5 | SQ9 Open(200)(W) | 33 35 38 42 42 | | No se usa |
| 0x0F9 | 5 | SQ1 Open(200)(W) | 35 37 40 44 44 | | No se usa |
| 0x0FE | 5 | SQ9 Open(200)(N) | 28 30 33 36 36 | | No se usa |
| 0x103 | 5 | SQ1 Open(200)(N) | 30 32 35 38 38 | | No se usa |
| 0x20A | 1 | Analog RX Volume | 13 | | Se usa: 4 bits bajos de FD6818 0x48 |
| 0x20B | 1 | Digital RX Volume | 39 | | Se usa: `GCR_DACL` |
| 0x300 | 40 | RX Freq(400), TX Freq(400): 5 uint32 BCD little-endian cada una, en unidades de 10 Hz | 400 417.5 435 452.5 470 | | Se usa: frecuencias de interpolación |
| 0x328 | 40 | RX Freq(136), TX Freq(136) | 136 145.5 155 164.5 174 | | Se usa: igual que arriba |
| 0xFFF | 1 | 0x02 | | | Se usa para encontrar el sector |

Aún sin localizar (los valores son 255 / 65535; el sector está lleno de 0xFF, así que no se puede buscar; tampoco se usan):

- Low / Mid / High Power(200), Analog Mode(300) / (200): todos 255
- RX Sensitivity(U) / (V): todos 255
- VOX 1 ~ 9: todos 65535
- Low Freq(V) / High Freq(V) (136.0 / 174.0): tanto 0x0C2 como 0x0CC contienen 136.0 y 0x0CE contiene 174.0; no se ha determinado qué par es. El resto de valores BCD de 0x0C2 ~ 0x0CB
  (150.0, 150.5, 173.8…) no se sabe qué significan.

## Elementos que usa este firmware

**Se usan todos los bytes que difieren entre radios.** La línea «Ajuste fino del cristal» del menú «Calibración» muestra los dos valores TX / RX.

### 4FSK

0x017 (UHF) / 0x0A6 (VHF) se escriben en la mitad baja de `RF_MOD_BIAS_CTRL`, con el byte alto y el bajo al mismo valor (`drivers/modem.c`,
`modem_set_frequency_calibration()`). Al entrar en recepción / transmisión DMR lo escribe `HRC7000SetDMRModemCalibration()`.

Entre puntos de frecuencia se interpola linealmente y se redondea, igual que en la tabla de potencia; en los puntos de calibración se usan los valores de la tabla; por debajo del primer punto y por encima del último se toman los
valores de los extremos, sin extrapolar. (Antes se usaba 1/f: se promediaba `frecuencia × valor` dentro de una banda y se dividía por la frecuencia; entre los dos extremos de la banda la diferencia era de 1 ~ 2; p. ej. en la radio verde a 136 MHz en VHF daba 238 y en la tabla figura 240.)

### RX Freq Adjust

0x027 se escribe en la mitad alta de `RF_MOD_BIAS_CTRL`. Antes se calculaba como `TX Freq Adjust + 384`: verde 111 + 384 = 495, naranja 110 + 384 = 494,
y ambas coincidían por casualidad; pero en la captura de otra radio figuraban 113 y 495, mientras que por la fórmula habría salido 497, con 2 de diferencia. Ahora se lee directamente y solo se usa la fórmula cuando estos dos
bytes de la tabla son 0x0000 o 0xFFFF.

### No usados

Son todos valores por defecto idénticos en las dos radios, no calibraciones individuales, por eso no se usan:

| Elemento | Este firmware | Motivo por el que no se usa |
|---|---|---|
| Analog Mode | La desviación de transmisión FM usa un valor fijo (`FM_DEV_COEF`, FD6818 0x40) | No se sabe cómo el fabricante lo escribe en los registros; en UHF los dos últimos puntos son 80 y en VHF 255, parece que no están rellenados. Para que la desviación sea exacta, medirla antes con un analizador de comunicaciones |
| SQ9 / SQ1 Open | El silenciador sigue una escala fija (`radio.c`, `squelch_level()`) | No se sabe con qué lectura lo compara el fabricante; en 400 estrecho SQ9 (17 ~ 21) es más bajo que SQ1 (19 ~ 23), lo cual no es lógico |
| RSSI 1 / 4 | El medidor S usa su propia conversión | Solo hay dos puntos; para que el medidor S sea exacto, medir con un generador de señal |
| Low Volt, Battery Adjust | Alarma de batería baja propia y «Calibración de batería» | No hace falta |
| Límites superior e inferior de banda | Nuestra propia tabla de bandas | No hace falta |

## Pendiente de comprobar

- En las capturas cada fila aparecía una sola vez, así que los offsets de arriba son seguros; pero solo se comprobó el Test Mode de la radio verde.
- Cambiando una celda y comparando una vez se pueden determinar también las filas de 255 / 65535: en Test Mode se cambia una celda en 1, se escribe en la radio, se lee el sector y se compara con el estado anterior, y luego se vuelve
  al valor original. Estas filas no se usan, no hay prisa.

Los datos del sector de esta radio son exclusivos de cada radio y no se incluyen en el repositorio.
