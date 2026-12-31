# CYBER PAINTER MOMENTS — VST3 Vocal con Transcripción IA (`whisper.cpp`) y Pantalla Flotante de Letra

**CYBER PAINTER MOMENTS** captura tu pista de voz en REAPER, la **transcribe palabra por palabra con IA offline (`whisper.cpp`)**, te permite **apilar múltiples efectos simultáneos** (de 14 disponibles) sobre cualquier palabra o frase, **ilumina en neón cada palabra en turno durante la reproducción**, e incluye una **pantalla flotante redimensionable** para ver la letra en grande mientras reproduces.

---

## 1. Descargar el Modelo de Transcripción (Solo 1 vez)
Para que el botón **`TRANSCRIBE`** convierta tu voz a texto real (español o inglés, 100% offline):
1. Descarga uno de estos modelos oficiales de Whisper desde Hugging Face (`ggerganov/whisper.cpp`):
   * **Rápido (~75 MB):** `ggml-tiny.bin` → `https://huggingface.co/ggerganov/whisper.cpp/resolve/main/ggml-tiny.bin`
   * **Recomendado (~142 MB, mejor precisión en español):** `ggml-base.bin` → `https://huggingface.co/ggerganov/whisper.cpp/resolve/main/ggml-base.bin`
2. Guárdalo en:
   ```
   Documentos\CyberPainterModels\ggml-base.bin
   ```
   *(El plugin lo detecta automáticamente al abrirse, o puedes seleccionarlo manualmente con el botón **`MODELO IA`**).*

---

## 2. Cómo compilar el VST3 en GitHub Actions (Windows x64)
1. Descomprime `CYBER_PAINTER_MOMENTS_PROYECTO.zip`.
2. Crea un repositorio nuevo en GitHub (ej. `CYBER-PAINTER-MOMENTS`).
3. Sube **todos los archivos** dentro de `CYBER_PAINTER_MOMENTS/` al repositorio.
   * **IMPORTANTE EN WINDOWS:** Activa *Ver > Mostrar > Elementos ocultos* para subir la carpeta `.github/workflows/build-windows.yml`.
4. Ve a la pestaña **Actions** → espera la marca verde (✓) en **Build CYBER PAINTER MOMENTS VST3 (Windows x64)**.
5. Descarga el Artifact **`CYBER_PAINTER_MOMENTS_VST3_Windows_x64`**, descomprímelo y copia **`CYBER PAINTER MOMENTS.vst3`** a:
   ```
   C:\Program Files\Common Files\VST3\
   ```
6. En **REAPER**: *Options > Preferences > Plug-ins > VST > Re-scan*.

---

## 3. Uso rápido en REAPER
1. Inserta **CYBER PAINTER MOMENTS** en tu pista vocal.
2. Presiona **`CAPTURE`** y dale Play en REAPER para grabar la frase/verso (hasta 45s). Vuelve a presionar `CAPTURE` para detener.
3. Elige idioma (`AUTO`, `ES` o `EN`) y presiona **`TRANSCRIBE`**.
4. Haz clic (o `Shift+Clic`) sobre las palabras, enciende uno o varios de los 14 efectos a la derecha, ajusta sus tarjetas y pulsa **`APPLY`**.
5. Presiona **`PANTALLA LETRA`** para abrir la ventana flotante redimensionable (con control de tamaño de texto y opción *Siempre visible*) y pulsa **`PLAY`** para ver iluminarse cada palabra en turno.
6. Arrastra **`DRAG TO DAW`** o **`DRAG FX ONLY`** directo a tu pista de REAPER.
