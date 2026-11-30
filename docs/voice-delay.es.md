# Retardo de voz (M17, DMR, NXDN, 2026-11-20)

Español: [voice-delay.es.md](voice-delay.es.md) · 中文：[voice-delay.md](voice-delay.md).

Es el tiempo que va desde que se pulsa el PTT en una radio hasta que sale sonido por el altavoz de la otra. Durante la llamada, el retardo es más o menos el mismo: la reproducción empieza y sigue a velocidad de tiempo real, y el búfer acumulado al inicio
se mantiene hasta el final de la llamada. Si el retardo es grande y las dos radios están cerca, quien habla parece un eco para el otro.

## Cómo medir

El firmware de depuración (`make DEBUG=1`) registra eventos en `p25_ev` (`src/services/p25_radio.c`, 64 entradas, marcas de tiempo en milisegundos); ambos extremos, emisor y receptor, anotan un evento en los puntos clave
(los números están al principio de `tools/debug/voice_delay.py`).

```sh
py tools/debug/voice_delay.py --tx COM23 --rx COM22 --runs 5 --hold 3
```

El script lee primero los contadores de tiempo de las dos radios por el cable de datos para alinear los relojes (toma el viaje redondo más corto, error de unos ±4 ms), borra el registro, mantiene pulsado el PTT del emisor
a través de la interfaz de prueba y, tras soltarlo, lee los registros de ambas; durante la emisión no toca las radios. Cada ejecución imprime las líneas de tiempo de eventos de los dos extremos y el tiempo «del PTT al primer sonido en el altavoz»,
así como el número de subdesbordamientos en el receptor (cola de reproducción vacía, se emite silencio). Ambas radios están en la misma frecuencia simplex, el mismo modo, con la misma versión de firmware (el script lee memoria según
las direcciones de símbolos del ELF) y se compilaron tras `make clean`: en varias versiones generadas con compilación incremental, la cabecera de voz de la primera transmisión al entrar en DMR nunca llegaba al otro lado (4 de 4 fallos),
mientras que con una compilación limpia 5 de 5 salieron bien; no se averiguó qué archivo objeto estaba obsoleto (las horas de archivo de la unidad E solo tienen precisión de 2 segundos).

## Resultados

| | Antes | Después (20 veces) |
|---|---|---|
| M17 | 314–338 ms | 216–235 ms (mediana 225) |
| DMR (simplex, transceptor por software) | 430–440 ms | 214–233 ms (mediana 224) |
| NXDN48 | 440–614 ms | 289–309 ms (mediana 295) |
| P25 (recepción pasada a software, véase [p25.es.md](p25.es.md), sección 5) | 250–264 ms | 224–232 ms |
| YSF (DN, 2026-11-26, véase [ysf/README.md](../ysf/README.md)) | 312–328 ms | 274–285 ms (3 veces) |

Como referencia: el NIST mide un retardo P25 simplex «de boca a oído» de unos 200 ms (NISTIR 8206). No se han encontrado cifras públicas para el DMR comercial.

## Dónde se va el tiempo (después de los cambios, medianas)

M17 (una trama de flujo cada 40 ms, dos tramas Codec 2):

| | ms |
|---|---|
| Establecimiento de RF | 38 |
| Primera trama de flujo entra en la cola de emisión (40 ms de micrófono + dos codificaciones) | 54 |
| Terminan de enviarse el preámbulo y el LSF; la primera trama de flujo lleva unos 63 ms esperando en la cola | |
| El receptor recibe el LSF y enciende la etapa de potencia (PA) | 137 / 148 |
| Se recibe la primera trama de flujo | 178 |
| Se acumulan las suficientes (2 tramas, 25 ms más de espera) | 213 |
| Primer sonido (el arranque de la PA de 85 ms es ahora el cuello de botella) | 225 |

DMR (un burst cada 60 ms, tres tramas AMBE+2): un encabezado de voz; la RF se enciende cuando la segunda trama está codificada; al recibir el encabezado de voz se enciende la PA y, al recibir el primer burst, se esperan 25 ms
más y se reproduce.

NXDN48 (una trama cada 80 ms, cuatro tramas AMBE+2): 60 ms de sincronización, preámbulo y trama VCALL (80 ms), y después tramas de voz; al recibir la primera trama verificada correctamente (normalmente la VCALL) se enciende la PA;
al recibir la primera trama de voz se esperan 10 ms más y se reproduce.

## Qué se cambió

**Reproducción (`voice_play.c`, común a los tres modos)**

- Antes solo se empezaba a abrir la PA cuando la cola tenía suficientes tramas acumuladas (M17 4, DMR 5, NXDN 6); durante los 85 ms de arranque de la PA (10 ms de ruta + 75 ms de PA) la voz seguía entrando en la cola: cuando
  salía el primer sonido ya se habían acumulado 6–9 tramas (120–180 ms), que se mantenían hasta el final de la llamada.
- Ahora, en cuanto empieza la llamada (el LSF en M17, el encabezado de voz en DMR, la primera trama con verificación correcta en NXDN), se llama a `voice_play_prepare()` para abrir la PA y reproducir silencio; la reproducción real comienza al
  acumular `start` tramas y cuando han pasado `start_ms` desde la primera (la fluctuación de llegada viene de entregar la grabación al software por bloques).

**Lectura de la grabación (`afrec_read()` de `p25_phy.c`)**

- El módem conmuta el búfer de grabación cada 256 muestras (32 ms). Ahora, mientras escribe la segunda mitad del bloque, se leen las 128 muestras de la primera mitad (≥ 18 ms después del cambio de bloque): el software obtiene los datos 16 ms antes y
  la fluctuación de llegada también se reduce a la mitad, por lo que el margen previo a la reproducción se pudo bajar de 40 a 25 ms.
- Si 30 ms después del cambio de bloque no aparece el siguiente (la tarea de recepción se retrasó y perdió el cambio), no se hace la lectura anticipada; tras arrancar se esperan dos cambios de bloque antes de empezar. En la versión de
  depuración se comprueba si las muestras leídas por adelantado cambiaron después (`afrec_early_mismatch`): unas 20 000 comprobaciones dieron 0. Se puede desactivar escribiendo 0 en `afrec_early`.

**Emisión DMR (`dmr_soft.c`)**

- De 3 encabezados de voz a 1: ETSI TS 102 361-1, apartado 5.1.2.2; en sistemas convencionales, "a voice LC header shall be sent" y el burst A va justo detrás. Con 3 encabezados el primer burst esperaba unos 120 ms más en la
  cola de emisión.
- La RF solo se enciende cuando se codifica la segunda trama AMBE+2 (`TX_KEY_AFTER`), de modo que al enviarse el encabezado de voz el primer burst ya está codificado. Esperando únicamente la primera trama, en unos 1/12 de las llamadas la
  cola de emisión se quedaba vacía entre el encabezado y el burst.
- **Si la cola de emisión se queda vacía un número impar de bloques, todos los bursts posteriores se desplazan al otro slot temporal** (el bloque vacío se emite como todo ceros y DMR alterna dos slots): el receptor alinea el slot según el
  encabezado de voz y después descarta la voz como si perteneciera al otro slot, sin sonido durante el resto de la llamada. Ahora `put_burst()` detecta un número impar de bloques con subdesbordamiento y añade un bloque vacío para volver a
  alinear el slot (contador `dmr_soft_tx_realigned`).

**Emisión YSF (`ysf_radio.c`)**

- `p25_phy_tx_put()` no comprobaba el espacio disponible: añadir otra trama con la cola llena la hace dar la vuelta y sobrescribir datos aún no enviados, con lo que se corrompe el flujo que emite el MODEM. Ahora, antes de poner en la cola cada bloque de cabecera, V-D, trama de fin y preámbulo, espera a que haya 624 dibits libres (480 de una trama más 144 de margen de un bloque), igual que `put_burst()` en DMR. No cambia la temporización de emisión.

**Recepción NXDN (`nxdn_radio.c`, `nxdn_core.c`)**

- Al empezar la llamada no se reiniciaba el origen del tiempo de espera: una llamada iniciada por la trama VCALL se daba por terminada en el acto mediante `poll()`, usando el tiempo de la llamada anterior, y volvía a empezar con la primera
  trama de voz (10 emisiones contadas como 14–16 llamadas, con la PA que se había encendido apagada otra vez).
- Condición de bloqueo: antes, con un par par/impar de LICH (el ruido la pasaba la mitad de las veces) y con un tipo de canal que no fuera de tráfico, se bloqueaba sin comprobar siquiera el SACCH; en reposo solía bloquearse sobre ruido; cuando
  el otro empezaba a transmitir había que perder el bloqueo (3 tramas, 240 ms) y volver a buscar, y se perdían la VCALL e incluso la primera trama de voz. Ahora se exige un canal de tráfico y el CRC correcto de SACCH o FACCH1; una vez
  bloqueado, si 2 tramas seguidas tienen el CRC incorrecto, se vuelve a buscar.
- Búsqueda: antes, tras superar el umbral por primera vez, se exploraba una trama entera más (80 ms) para elegir el mejor pico; ahora solo se miran 4 símbolos para tomar el pico y se intenta descodificar enseguida; si no se consigue, se
  continúa buscando desde ahí (las muestras están en un búfer circular, no se pierden). En el PC, los 10 fragmentos de grabación de `nxdn/c/run.py` dan el mismo resultado.
- La llamada se inicia en cuanto pasa el CRC la primera trama con SACCH válido, sin esperar a descodificar la VCALL (el FACCH1 de la VCALL a veces se descodifica mal); más adelante, si se lee que la VCALL es una llamada individual de otra
  persona, se termina.

## Se puede seguir mejorando

- M17: descartar en el emisor los primeros ~60 ms de sonido del micrófono tras pulsar el PTT (el preámbulo y el LSF los exige el protocolo, la primera trama de flujo solo puede esperar a que terminen) ahorra unos 60 ms; el coste es que, si se
  habla nada más pulsar, se come el principio de la primera palabra. El arranque de la PA de 85 ms es ahora el cuello de botella del receptor M17.
- DMR: al final de la llamada (entre terminar de reproducir la última supertrama y recibir la trama de terminación), a veces se registran decenas de milisegundos de silencio como subdesbordamiento.
- NXDN: la demodulación sigue fijando el nivel una sola vez por trama según la palabra de sincronización, sin la reestimación del nivel por decisión ni el ecualizador de tres derivaciones que tienen DMR / M17; el comportamiento con señal
  débil habrá que medirlo con grabaciones de señal débil (siguiente paso).
