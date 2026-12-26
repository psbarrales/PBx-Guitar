# PBx Base · GP-50 · Base-V5

[English](#english) · [Español](#español) · [Português](#português)

| Language / Idioma | Flag | LCD | File / Archivo / Arquivo |
| --- | --- | --- | --- |
| English | en | P1.1.0E | `PBx-Guitar-GP50-P1.1.0E-Base-V5-EN-a7478da8ea76.bin` |
| Español | es | P1.1.0S | `PBx-Guitar-GP50-P1.1.0S-Base-V5-ES-c5412e871ee5.bin` |
| Português | pt | P1.1.0P | `PBx-Guitar-GP50-P1.1.0P-Base-V5-PT-f07e08c5ea6a.bin` |

[SHA-256](pbx/locale/README.md) · [Z1.1.0B](pbx/README.md#full-local-verification-for-maintainers) · [DLY](pbx/locale/dly/README.md)

## English

**Build.** From the repository root, use Python 3.11+, Git, a C11 compiler and the pinned NDS32 tools. Set absolute paths for `STOCK` (your authorized GP-50 1.1.0 firmware), `PBX_B` (the exact Z1.1.0B image), `NDS_PREFIX` (compiler prefix), `LZO_LIBRARY` (liblzo2) and `PRIVATE` (an existing private folder outside the checkout). The first command runs host checks without firmware. The second builds the English image. Omit `--output` and its path for an in-memory check. The source tree excludes vendor firmware and original private artwork required to reproduce B. Compare the full SHA-256 before use. Older P builds have the same LCD label.

```sh
python3 -IBS pbx/locale/check.py --language en --sanitize
python3 -IBS pbx/locale/build.py "$STOCK" --base-b "$PBX_B" --language en \
  --nds "$NDS_PREFIX" --lzo "$LZO_LIBRARY" \
  --output "$PRIVATE/PBx-Guitar-GP50-P1.1.0E-Base-V5-EN-a7478da8ea76.bin"
```

**Play and save.** From Home press PARA, turn K1 to BASE, SC1 or SC2, then open Edit Chain. An empty scene begins as a working copy. EXIT keeps the sound. Use SAVE, verify the name and preset number, then confirm the scene with SAVE. A different preset number replaces that entire destination. Hold B outside Tap to cycle Preset Nav → Stomp → Scene Nav. With both LEDs yellow, A/B select the previous/next existing scene. Scene Nav ends on power-off. MIDI CC104 recalls existing scenes with 0 = BASE, 1 = SC1 and 2 = SC2. Home shows enabled modules and any module assigned to Stomp 1 or 2. Edit Chain always shows the full chain.

**Delay and backup.** Back up first and test on a spare preset. Supported models store model, Sync, time or division and Tail (Trail) per scene. Slapback uses 20–300 ms and Trail only for timing and tails. DLY parameter assignments to EXP, knobs or A/B can prevent switching models. A bypass-only stomp is allowed. After NOT SAVED, automatic reload may discard drafts. If VERIFY appears, check the saved state before retrying. V5 records containing independent Slapback settings cannot be edited in U1. Restore the prior backup for a downgrade.

## Español

**Compilar.** Desde la raíz del repositorio usa Python 3.11 o posterior, Git, compilador C11 y las herramientas NDS32 indicadas. Define rutas absolutas para `STOCK` (firmware autorizado GP-50 1.1.0), `PBX_B` (imagen exacta Z1.1.0B), `NDS_PREFIX` (prefijo del compilador), `LZO_LIBRARY` (liblzo2) y `PRIVATE` (carpeta privada existente fuera del repositorio). El primer comando prueba el código sin firmware. El segundo genera la imagen en español. Omite `--output` y su ruta para verificar en memoria. El repositorio excluye el firmware del fabricante y el arte privado necesario para reproducir B. Comprueba el SHA-256 completo porque una versión P anterior muestra la misma etiqueta.

```sh
python3 -IBS pbx/locale/check.py --language es --sanitize
python3 -IBS pbx/locale/build.py "$STOCK" --base-b "$PBX_B" --language es \
  --nds "$NDS_PREFIX" --lzo "$LZO_LIBRARY" \
  --output "$PRIVATE/PBx-Guitar-GP50-P1.1.0S-Base-V5-ES-c5412e871ee5.bin"
```

**Tocar y guardar.** En Home pulsa PARA, gira K1 para elegir BASE, SC1 o SC2 y abre Edit Chain. Una escena vacía comienza como copia de trabajo. EXIT mantiene el sonido. Pulsa SAVE, revisa nombre y número de preset y confirma la escena con SAVE. Otro número reemplaza todo el preset de destino. Fuera de Tap, mantén B para alternar Preset Nav → Stomp → Scene Nav. Con ambos LED amarillos, A/B pasan a la escena anterior o siguiente existente. Scene Nav se pierde al apagar. MIDI CC104 recupera escenas existentes con 0 = BASE, 1 = SC1 y 2 = SC2. Home muestra los módulos encendidos y los asignados a Stomp 1 o 2. Edit Chain muestra la cadena completa.

**Delay y respaldo.** Haz una copia y prueba en un preset desechable. Los modelos compatibles guardan por escena modelo, Sync, tiempo o división y Tail (Trail). Slapback admite 20–300 ms y Trail, sin Sync. Las asignaciones de parámetros DLY a EXP, knobs o A/B pueden impedir el cambio de modelo. Se admite un stomp de bypass. Tras SIN GUARDAR, la recarga automática puede descartar borradores. Si se pide verificar, comprueba el estado guardado antes de reintentar. U1 no edita los registros V5 con Slapback independiente. Para volver a versiones anteriores restaura el respaldo previo.

## Português

**Compilar.** Na raiz do repositório, use Python 3.11 ou posterior, Git, compilador C11 e as ferramentas NDS32 indicadas. Defina caminhos absolutos para `STOCK` (firmware autorizado GP-50 1.1.0), `PBX_B` (imagem exata Z1.1.0B), `NDS_PREFIX` (prefixo do compilador), `LZO_LIBRARY` (liblzo2) e `PRIVATE` (pasta privada existente fora do repositório). O primeiro comando testa o código sem firmware. O segundo gera a imagem em português. Omita `--output` e o caminho para verificar em memória. O repositório exclui o firmware do fabricante e a arte privada necessária para reproduzir B. Confira o SHA-256 completo porque uma versão P anterior exibe o mesmo rótulo.

```sh
python3 -IBS pbx/locale/check.py --language pt --sanitize
python3 -IBS pbx/locale/build.py "$STOCK" --base-b "$PBX_B" --language pt \
  --nds "$NDS_PREFIX" --lzo "$LZO_LIBRARY" \
  --output "$PRIVATE/PBx-Guitar-GP50-P1.1.0P-Base-V5-PT-f07e08c5ea6a.bin"
```

**Tocar e salvar.** Na tela Home, pressione PARA, gire K1 para escolher BASE, SC1 ou SC2 e abra Edit Chain. Uma cena vazia começa como cópia de trabalho. EXIT mantém o som. Pressione SAVE, confira o nome e o número do preset e confirme a cena com SAVE. Outro número substitui todo o preset de destino. Fora de Tap, segure B para alternar Preset Nav → Stomp → Scene Nav. Com os dois LEDs amarelos, A/B selecionam a cena anterior ou seguinte existente. Scene Nav termina ao desligar. MIDI CC104 recupera cenas existentes com 0 = BASE, 1 = SC1 e 2 = SC2. Home mostra os módulos ligados e os atribuídos a Stomp 1 ou 2. Edit Chain mostra a cadeia completa.

**Delay e cópia de segurança.** Faça um backup e teste em um preset descartável. Os modelos compatíveis salvam por cena o modelo, Sync, tempo ou divisão e Tail (Trail). Slapback aceita 20–300 ms e Trail, sem Sync. Atribuições de parâmetros DLY a EXP, knobs ou A/B podem impedir a troca de modelo. Um stomp de bypass é permitido. Após NÃO SALVO, a recarga automática pode descartar rascunhos. Se aparecer um aviso de verificação, confira o estado salvo antes de tentar novamente. U1 não edita registros V5 com Slapback independente. Para voltar a versões anteriores, restaure o backup anterior.
