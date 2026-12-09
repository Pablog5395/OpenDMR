# GPS / APRS sobre YSF (mainline)

Rama prevista: `feat/ysf-gps` desde la mainline (`fix/battery-low-tot-pr`).
Prioridad: 2 (después del fix de Wires-X).

## Concepto

Lo que las Yaesu llaman “GPS/APRS” dentro de una llamada YSF no es AX.25: son 20 bytes propietarios en DT1/DT2 de las tramas V/D modo 2 (DN). YSFGateway/urfd-ng los decodifican y los publican en APRS-IS si hay hotspot/gateway.

- DN: FT=7, FN6 = DT1 (10 bytes), FN7 = DT2 (10 bytes).
- V/D-1: DT1..DT5 en FN3..FT (20 bytes cada uno).
- VW: no lleva GPS (no hay DCH de datos).

## Formato (resumen)

| Offset | Contenido |
|---|---|
| 0 | tipo/mensaje (no documentado) |
| 1–2 | firma `22 62` (short) o `47 64` (long) |
| 3 | `5F` constante observada |
| 4 | modelo de radio (`25` FTM-400D, `29` FTM-100D, `33` FT-5D, …) |
| 5–8 | latitud: grados, minutos, unidades, N/S |
| 9–10 | últimas centésimas de latitud + grupo/dirección de longitud |
| 11–13 | longitud codificada |
| 14–17 | desconocido (¿velocidad/rumbo/altitud?); el gateway lo ignora |
| 18 | `03` fin |
| 19 | suma de 0..18 |

Fuente: `ysf/facts.md`, g4klx `YSFGateway/GPS.cpp`, `urfd-ng` `YSFGps.cpp`.

Vectores reales:

- `1D 22 62 5F 29 54 30 53 52 52 55 71 5F 2F 6C 21 52 20 03 FA` → 40.5375 N, -105.1198 W.
- `7E 22 62 5F 29 50 30 50 50 50 30 76 58 1C 6C 20 1C 20 03 DF` → 0,0 (se decodifica, pero no se muestra).

## Fases

### 1. Códec + tests
- `src/services/ysf_gps.{c,h}`:
  - `ysf_gps_decode()`, `ysf_gps_encode()`, `ysf_gps_reset()`, `ysf_gps_add_vd2()`, `ysf_gps_add_vd1()`.
  - Aritmética entera; rechazar suma/firma/nibbles/rangos inválidos.
  - `0,0` = sin fix para pantalla/envío.
- Tests C + Python con los vectores reales y round-trip.

### 2. RX + pantalla
- `ysf_call_t` con `has_location`, `latitude_e5`, `longitude_e5`.
- `ysf_radio.c`: acumular DT1/DT2 (DN) y DT1..DT5 (V/D-1); decodificar al llegar FN==FT.
- `last_heard_set_callsign_location()`.
- Panel QSO: posición en el centro, bajo el indicativo (distancia/rumbo o coordenadas), como la línea de DMR.
- Últimos oídos: ya pinta `has_location`.

### 3. TX en llamadas DN
- `ysf_core.c`: FN6/DT1 y FN7/DT2, FT=7.
- `ysf_radio.c`: si hay posición y la opción está activa, FT=7; si no, FT=6 con el relleno actual.
- `ysf_radio_set_gps()` desde `radio_tx.c` con `extra_option(YSF_GPS) && aprs_is_active()`.
- Opción `YSF` (default off) en Opciones → APRS, sin icono: es la posición en las llamadas de voz.
  (No es la baliza: esa va en “Send via”.)

### 4. Baliza YSF (1b)
- Transmisión corta de datos con DT1/DT2 y voz de silencio (patrón de `ysf_radio_send_dtmf`).
- `APRS_VIA_YSF` y `All` (el valor interno `APRS_VIA_BOTH`) en “Send via”: SK1+3 / auto / smart / PTT en un canal YSF; MMDVM/YSFGateway
  la sube a APRS-IS si está configurado. Independiente de la opción `YSF` de las llamadas.
- Avisos “APRS enviando/enviado”.

### 5. V/D-1
- Extender el TX y RX a DT1..DT5 cuando se agregue el modo V/D-1.
- VW queda sin GPS.

## Pruebas

- Vectores y round-trip en C/Python.
- Loopback con `ysf_core`.
- Radio a radio: DN, V/D-1 (cuando exista), baliza.
- Regresión: opción off → FT=6; APRS off → no envía; sin fix → no envía.

## Criterios de aceptación

- Se ve la posición de la otra estación en panel QSO y últimos oídos.
- Nuestra posición sale en las llamadas DN cuando la opción y APRS están activos.
- El formato decodifica los vectores reales.
- No se rompe la llamada DN normal con FT=6.
