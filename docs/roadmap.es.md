# Plan de desarrollo

Español: [roadmap.es.md](roadmap.es.md) · English: [roadmap.en.md](roadmap.en.md) · 中文：[roadmap.md](roadmap.md).

OpenDMR es un proyecto que se hace en el tiempo libre; lo que sigue es solo lo que se planea hacer y el orden aproximado, **sin fechas**; el orden puede cambiar. Se agradecen las sugerencias en [Issues](https://github.com/va3bpf/OpenDMR/issues), o puedes enviar directamente un PR.

## Próximo

**APRS** (la frecuencia de baliza, APRS sobre DMR y APRS por satélite ya se terminaron en 0.6.0)

- Pruebas en el aire: recibir las balizas con un decodificador APRS / aprs.fi, la información QSY, el reenvío por satélite
- APRS sobre DMR: confirmar que una pasarela (BrandMeister) puede decodificar el informe LRRP ([#72](https://github.com/va3bpf/OpenDMR/pull/72))

**Radio**

- A veces no hay audio después de cambiar de frecuencia ([#65](https://github.com/va3bpf/OpenDMR/issues/65))

**Software de programación (OpenDMR CPS)**

- APRS por satélite: crear con un clic una configuración APRS con el mismo nombre del satélite (la ruta, p. ej. `RS0ISS` para la ISS o `DP0SNX` para SONATE-2)
- Elegir el icono APRS de una lista, en lugar de escribir el carácter a mano ([CPS #8](https://github.com/va3bpf/opendmr-cps/pull/8))
- Editar DTMF y las demás partes que ahora se escriben de vuelta sin cambios

**Manual**

- Volver a tomar el resto de capturas de pantalla con el nuevo medidor S y los temas

## Más adelante

- Avisos de voz
- Escribir la calibración (ahora solo se lee)
- Que las dos opciones «Encendido seguro» y «Sat (Manual / Auto)» surtan efecto de verdad
- Pruebas en el aire: el CW ID del hotspot, los pases de satélite, el talkaround, el orden por distancia, el retardo del squelch de AM / SSB

**P25** (véase [p25.es.md](p25.es.md), sección 6)

- En la primera llamada después de encender no se recibe la HDU
- Llamadas privadas
- Medir la sensibilidad con señal débil; pruebas de interoperabilidad con radios P25 comerciales y hotspots MMDVM
- Tratamiento del enlace ascendente y descendente del repetidor

**NXDN** (recepción y transmisión NXDN48 terminadas, véase [nxdn/README.md](../nxdn/README.md))

- Una base de datos de ID NXDN a indicativo (para mostrar el indicativo de quien llama)
- Mejorar la demodulación (unos 1.4 % de errores de bit en las tramas de voz en el aire: un ecualizador)
- Pruebas de interoperabilidad con radios NXDN comerciales

**M17** (recepción y transmisión de voz en simplex terminadas en 0.7.0)

- Calidad de voz: Codec 2 3200 suena más apagado que AMBE+2; se sigue buscando cómo mejorarlo
- Pruebas de interoperabilidad con un hotspot MMDVM; registrar las llamadas M17 en Últimas llamadas

**YSF** (recepción y transmisión de voz en simplex DN de System Fusion terminadas, véase [ysf/README.md](../ysf/README.md))

- Reproducir VW (IMBE a tasa completa): el decodificador IMBE está en la capa P25 y debe estar disponible junto al de AMBE
- Soporte en el CPS para canales YSF (modo, DG-ID); registrar las llamadas YSF en Últimas llamadas
- Pruebas en el aire con radios Yaesu; GPS (DT1/DT2), Wires-X

**DMR por software** (la recepción y transmisión en simplex pasaron a software en 0.7.0: menos errores de bit con señal débil)

- Transmisión en modo repetidor por software, alias del hablante / GPS al transmitir, datos APRS, modo hotspot
- Al final, dejar de necesitar el motor DMR del HR_C7000

## En consideración (requiere mucho tiempo y equipo de prueba)

- NXDN96, troncalización y cifrado NXDN
- Cifrado P25 (DES / AES), troncalización y Phase 2 (TDMA)
