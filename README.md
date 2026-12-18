# NovaFX para OBS

**El plugin propio de [NovaFX Pack](https://github.com/gonzv10/NovaFX-Pack).** Agrega un menú **NovaFX** a la barra de OBS con:

- **Mis plugins (Centro NovaFX)**: tus plugins en tarjetas, con para qué sirve cada uno, dónde encontrarlo en OBS y su versión. Tiene buscador ("blur", "sombra", "audio"...).
- **Buscar actualizaciones**: revisa GitHub y te avisa si hay versiones nuevas, con un botón para descargar el instalador nuevo. También revisa sola al abrir OBS, como mucho cada 12 horas, y si hay novedades el menú cambia a **NovaFX (2)**. NovaFX nunca instala nada por su cuenta.
- **Zonas seguras de TikTok**: una fuente con plantillas por dispositivo (Android 20:9 y 19,5:9, iPhone 12 a 17, Pro Max, SE, iPad y tablets Android) que marca en rojo lo que tapa la interfaz de TikTok LIVE (nombre y espectadores arriba, comentarios abajo, botones a la derecha) y en verde la zona libre. En los celulares más angostos que tu live también oscurece los costados que esa pantalla recorta. Se oculta sola mientras transmites, grabas o usas la cámara virtual, así nunca aparece en tu directo.

## Instalación

La forma fácil: usa **NovaFX Pack**, que ya incluye este plugin en sus perfiles.

A mano: descarga `novafx-…-windows-x64.zip` desde [Releases](../../releases) y copia la carpeta `novafx` dentro de `C:\ProgramData\obs-studio\plugins\`. Requiere OBS 30 o más nuevo.

## Uso

1. Configura OBS con lienzo vertical (Ajustes → Video → 1080x1920).
2. Menú **NovaFX → Agregar zonas seguras de TikTok**. La fuente queda arriba de todo y bloqueada.
3. Acomoda tu cámara, el juego y las alertas dentro de la zona verde.
4. Haz doble clic en la fuente y elige en **Ver como en** el celular de tu público. Las medidas son aproximadas: si quieres afinarlas, elige **Personalizado** y compáralas con una captura de un live desde tu celular.

## Compilar

El proyecto usa la [plantilla oficial de plugins de OBS](https://github.com/obsproject/obs-plugintemplate). Al subirlo a GitHub, Actions compila solo las versiones de Windows, macOS y Linux. Para publicar una versión, crea un tag (`git tag 1.0.1 && git push --tags`) y Actions arma un borrador de Release con los archivos.

En Linux, con `libobs-dev` y `qt6-base-dev`:

```bash
cmake --preset ubuntu-x86_64
cmake --build build_x86_64
```

### Pruebas

```bash
# Cálculo de las zonas (no necesita OBS)
cc -std=c11 -Isrc tests/test-zonas.c src/zonas-calculo.c -lm -o test-zonas && ./test-zonas

# Render real de la fuente con libobs (necesita X11; sirve xvfb-run)
cc -std=gnu11 -I/usr/include/obs tests/render-test.c -lobs -lX11 -o render-test
xvfb-run ./render-test build_x86_64/novafx.so data zonas.ppm
```

`tests/centro-preview.cpp` abre el Centro NovaFX fuera de OBS con datos de ejemplo y guarda capturas de cada pestaña.

### Archivos compartidos con NovaFX Pack

`data/plugins.json`, `data/scripts/NovaFX.Common.ps1` y `data/scripts/estado.ps1` son copias de los del repo NovaFX Pack: el Centro NovaFX los usa para mostrar los plugins y revisar versiones. Si cambias el pack, vuelve a copiarlos aquí.

## Licencia

GPL-2.0 o posterior (como OBS). NovaFX es un proyecto independiente, sin relación con OBS Project.
