# Aspectos clave de los registros de FD6818
Español: [fd6818-registers.es.md](fd6818-registers.es.md) · 中文：[fd6818-registers.md](fd6818-registers.md).

FD6818 es compatible a nivel de registros con **BK4819 de Beken** (el chip que usa Quansheng en el UV-K5), verificado el 2026-11-04: los valores leídos en esta radio, 0x71 = 0x8517, 0x72 = 0x2854,
0x44 = 0x9009, 0x45 = 0x31A9 y 0x74 / 0x75 = 0xF50B son los valores de reset predeterminados de BK4819; 0x30 transmisión 0xC1FE / recepción 0xBFF1, 0x37 = 0x1D0F,
la tabla AGC de 0x10 ~ 0x14 también son valores típicos de BK4819. Por tanto, el significado de los registros se rige por el manual oficial de BK4819.

Documentación (no se incluye en el repositorio):

- Beken, «BK4819 Registers V1.1» (REG-BK4819-E02): https://github.com/egzumer/uv-k5-firmware-custom/files/13532694/BK4819.Registers_V1.1.pdf
- RadioFoundry, descripción del hardware del Radioddity DB25-D (sección 4.4, BK4819; sección 4.8, secuencia de tonos de FD6818): https://radiofoundry.org/docs/spec/hardware-db25d
- El controlador BK4819 del firmware de código abierto de UV-K5 (egzumer/uv-k5-firmware-custom) sirve de referencia para la forma de escribir los registros.

El cristal se considera de 13/26 MHz (el coeficiente de subtono 20.64888 coincide con `CTCSS_SCALE` de este firmware).

## Registros relacionados con el audio

| Registro | Bits | Significado |
|---|---|---|
| 0x30 | 9 | habilitar DAC de audio (para que esta radio emita sus propios tonos al transmitir hay que ponerlo a 1: 0xC1FE → 0xC3FE; la rutina de tonos de fábrica usa 0xC3FA) |
| 0x47 | 11:8 | selección de salida de audio: 0 silencio, 1 audio normal, 2 salida de Tone1 al recibir, 3 salida de tono de aviso al transmitir (primero activar Tone1 y poner 0x30 bit 9), 6 subtono (prueba), 8 FSK (prueba) |
| 0x47 | 13 | ganancia posterior a la demodulación +6 dB |
| 0x48 | 11:10 / 9:4 / 3:0 | ganancia de recepción Gain1 (0 ~ -18 dB) / Gain2 (-26 ~ +5.5 dB) / ganancia DAC (unos 2 dB por paso); este firmware escribe 0x31E0 \| volumen calibrado |
| 0x50 | 15 | silenciar el micrófono de transmisión («para enviar DTMF, etc.»). 0x3B20 normal, 0xBB20 / 0xBB18 silenciado: lo del proyecto anterior de que «el desplazamiento BB20 era demasiado pequeño» era que el micrófono estaba silenciado |
| 0x51 / 0x52 | — | transmisión CTCSS / CDCSS, tono de cola (desplazamiento de fase de 120° / 180° / 240° o 134.4 Hz) |
| 0x58 ~ 0x5F | — | recepción/transmisión FSK (fábrica usa 0x3065330, 0x3065b38) |
| 0x70 | 15 / 14:8 | habilitación / ganancia de Tone1 |
| 0x70 | 7 / 6:0 | habilitación / ganancia de Tone2 (también ganancia FSK) |
| 0x71 | 15:0 | palabra de frecuencia de Tone1 = Hz × 10.32444 |
| 0x72 | 15:0 | palabra de frecuencia de Tone2 / FSK = Hz × 10.32444 |
| 0x52 | 15 / 14:13 | tono de cola: bit 15 activa, 14:13 = 0 134.4 Hz (DCS), 1 120°, 2 180°, 3 240° de desplazamiento de fase; normalmente 0x028F |

## Uso de fábrica y de otros fabricantes

- Fábrica al enviar datos / tonos (0x3065a88): 0x50 = 0xBB18 (micrófono silenciado), 0x30 = 0xC3FA para transmitir; al terminar, 0x50 = 0x3B18.
- RadioFoundry documenta los tonos de FD6818: escribir 0x71 y 0x70, 0x30 = 0xC3FA, 0x47 = 0x7840; para detenerlos, 0x70 = 0 y 0x47 = 0x7040.
  (En aquella radio los bits altos de 0x47 son distintos de los de esta; aquí se usan 0x6042 / 0x6142, cambiar solo los bits 11:8).
- Transmisión de voz FM de fábrica: 0x50 = 0x3B18, FD6818 usa su propio canal de micrófono y la banda base no activa FM_PTT (véase architecture.md sección 7).
- Tono de cola de fábrica (0x300E84C, igual que BK4819_GenTail() del firmware de UV-K5, según el parámetro): 0x07 = 0x046F (generador de subtono cambiado a 55 Hz) o 0x52 =
  0x828F / 0xA28F / 0xC28F / 0xE28F. Al terminar la transmisión (0x300DD44), según el ajuste se usa un desplazamiento de 240° (0xE28F) o 55 Hz y se esperan 300 ms antes de dejar de transmitir.

## Uso en este firmware

- Tonos de tecla y futuras locuciones: canal de tonos de aviso de la banda base HR_C7000 (como en OpenGD77); al reproducirlos, la conmutación de audio 0x2F se pone en bajo.
- Tonos «por aire» al inicio y el fin de la transmisión FM, 1750 Hz al pulsar SK2 durante la transmisión y DTMF al pulsar teclas numéricas: Tone1 (el DTMF añade Tone2), 0x30 = 0xC3FA
  (ADC del micrófono apagado, DAC AF encendido, igual que los tonos de fábrica); al terminar, 0x70 = 0 y 0x30 = 0xC1FE. Ganancia = nivel del tono por aire × 12 (el firmware de UV-K5 usa 66).
- Los tonos propios de inicio y fin de transmisión y la monitorización local de 1750 / DTMF: canal de tonos de aviso de la banda base, igual que los tonos de tecla.
- Eliminación del tono de cola: como en fábrica, DCS transmite 134.4 Hz (0x828F) y CTCSS usa el desplazamiento de 240° o 55 Hz según el ajuste; se deja de transmitir a los 300 ms y se reescribe 0x52 = 0x028F.
  La detección del tono de cola en recepción todavía no está hecha.
- MDC1200 PTT ID (`services/mdc1200` compone el paquete, `fd6818_tx_fsk()` lo envía): siguiendo BK4819_send_MDC1200() del firmware de UV-K5 (OneOfEleven),
  0x58 = 0x3C03 (FFSK 1200/1800), 0x72 = 1200 Hz, 0x70 = 0x0080 | 96, 0x2B = 0x0005 (desactivar preénfasis y filtro paso alto de 300 Hz),
  0x40 desviación 850 (estrecha) / 1050 (ancha), 0x51 desactiva temporalmente el subtono, 0x59 preámbulo de 4 bytes y sincronismo de 4 bytes (byte de sincronismo 0, la sincronización MDC va incluida en los datos),
  0x5C = 0x5625 (sin CRC), los datos se escriben de 16 bits en 0x5F, 0x3F activa la interrupción de fin de transmisión y se consulta 0x0C bit 0 / 0x02 bit 15 para esperar a que termine.
  El ID de unidad son los últimos 4 dígitos decimales del DMR ID (1234 equivale a 0x1234).
