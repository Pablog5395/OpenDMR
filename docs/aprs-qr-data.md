# Datos de estación APRS por QR («Datos APRS»)

Documento para quien quiera hacer una aplicación que lea el QR de una estación APRS
mostrado por **Peperina** (Baofeng DM-32 / DM-32UV). Es la tercera página de la
pantalla QR que se abre con la **tecla de menú** desde la pantalla de datos de una
estación escuchada (la que se abre sola al recibir una baliza en un canal APRS
analógico, o desde **Últ. escuchado**).

![Pantalla Datos APRS en la radio](aprs-qr-data.png)

## Páginas de la pantalla QR

| Página | Contenido | Cuándo aparece |
|---|---|---|
| 1/3 | `geo:` + latitud,longitud (mapas Android: OsmAnd, Organic Maps…) | La estación tiene posición |
| 2/3 | `https://maps.apple.com/?q=` + latitud,longitud (Apple Maps) | La estación tiene posición |
| 3/3 (o 1/1) | JSON con los datos de la estación (este documento) | Siempre |

- Con posición: tres páginas, la de datos es **3/3**.
- Sin posición: solo la página de datos, **1/1** (sin flechas de página).
- ◀ ▶ (o ▲ ▼, o el knob) cambian de página. El botón de atrás (tecla roja)
  cierra la pantalla; no se cierra sola.

## El contenido del QR

Texto plano **UTF-8**, un objeto **JSON** (RFC 8259), codificado en un QR
estándar (modo byte, corrección de errores **M**, versiones 1 a 6, hasta **106
bytes**). No lleva prefijo de URL ni esquema propio: el texto empieza
directamente por `{"call":"`.

```json
{"call":"LU1ABC-9","lat":-34.60370,"lon":-58.38160,"alt":376,"cmt":"Comentario de prueba"}
```

| Clave | Tipo | Presencia | Significado |
|---|---|---|---|
| `call` | string | Siempre | Indicativo de la estación escuchada (origen del paquete APRS, con SSID si lo tiene; p. ej. `LU1ABC-9`) |
| `lat` | number | Solo si la estación envió posición | Latitud en grados decimales, positiva al norte, 5 decimales (resolución ~1 m) |
| `lon` | number | Solo si la estación envió posición | Longitud en grados decimales, positiva al este, 5 decimales |
| `alt` | number (entero) | Solo si el APRS trae altura | Altitud en **metros** sobre el nivel del medio marino, redondeada; se decodifica de la altitud APRS en pies (`/A=...`, Mic-E `xxx}`, posición comprimida) |
| `cmt` | string | Solo si la estación envió comentario o estado | Comentario/estado APRS; se quita la extensión de altitud `/A=...`; los caracteres especiales de JSON van escapados (`\"`, `\\`, `\u00XX`) |

- Las claves ausentes **no aparecen**; no se envían `null` ni valores vacíos.
- `lat`, `lon` y `alt` son números JSON, **no** strings.
- El orden de las claves es el de la tabla, pero la app no debe depender del
  orden.
- Ignorá claves desconocidas que se agreguen en el futuro (compatibilidad).
- `call` y `cmt` pueden venir de cualquier estación escuchada por aire: tratalos
  como texto **no confiable** (validalo y escapalo si lo mostrás en HTML/una
  base de datos). `lat`/`lon`/`alt` también conviene validarlos (`lat` entre
  -90 y 90, `lon` entre -180 y 180, `alt` razonable).

### Ejemplos reales

Estación con posición, altura y comentario:

```json
{"call":"LU1ABC-9","lat":-34.60370,"lon":-58.38160,"alt":376,"cmt":"Comentario de prueba"}
```

Estación sin altura (no se envía `alt`):

```json
{"call":"LU1ABC-9","lat":-34.60370,"lon":-58.38160,"cmt":"En ruta"}
```

Estación sin posición (solo hay una página de datos):

```json
{"call":"LU2XYZ","cmt":"Estación fija"}
```

Estación sin comentario:

```json
{"call":"LU1ABC-9","lat":-34.60370,"lon":-58.38160}
```

### Límite de tamaño y recorte

- El JSON completo no puede superar **106 bytes** (límite del QR versión 6,
  corrección M).
- El comentario guardado de la estación ocupa hasta **31 bytes**. Si el JSON
  escapado no entra en 106 bytes, `cmt` se recorta en un límite de carácter
  UTF-8 válido (nunca deja JSON inválido ni parte un carácter multibyte). Por
  eso el comentario escaneado puede ser más corto que el original.
- `call`, `lat`, `lon` y `alt` nunca se recortan; siempre entran.

### Cómo leerlo en la app

Cualquier lector de QR devuelve el texto tal cual; no es necesario interpretar
los QR de las páginas 1/2 (esos son enlaces para el navegador/mapas). En la
página de datos, el texto es siempre un objeto JSON válido. Ejemplo en Python:

```python
import json

def leer_datos_aprs(texto_qr):
    d = json.loads(texto_qr)
    call = d.get("call")
    if not isinstance(call, str) or not call:
        raise ValueError("QR sin estación APRS")
    lat = d.get("lat")
    lon = d.get("lon")
    alt = d.get("alt")
    cmt = d.get("cmt", "")
    # lat/lon/alt pueden faltar; validar tipos y rangos antes de usarlos
    return {"call": call, "lat": lat, "lon": lon, "alt": alt, "cmt": cmt}
```

Para distinguir el QR de datos de los de mapa al escanear cualquier página:
las páginas 1 y 2 empiezan con `geo:` o `https://maps.apple.com/`; la página de
datos empieza con `{` y tiene la clave `call`.

## Para probar en la radio

1. Actualizar con el package **Peperina 0.12.8 r2** (o posterior).
2. Ponerse en un canal APRS analógico (por ejemplo 144.390) o abrir una
   estación APRS en **Últ. escuchado**.
3. En la pantalla de la estación, tocar la **tecla de menú** (≡ QR).
4. Pasar a la página **Datos APRS** (◀ ▶) y escanear el QR con la app de prueba.

Captura real decodificada de la página de datos:

```
{"call":"LU1ABC-9","lat":-34.60370,"lon":-58.38160,"alt":376,"cmt":"Comentario de prueba"}
```
