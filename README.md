# FELINO KONTROL 1.0 (VST3, C++17, JUCE 8.0.6)

## Compilar para Windows 11
**GitHub:** crea un repositorio nuevo, sube todo el contenido de esta carpeta y comprueba que existe
`.github/workflows/build.yml` (si falta, créalo con *Add file → Create new file*). En *Actions* descarga
el artefacto **FELINO-KONTROL-VST3-Win64** cuando la ejecución salga en verde.

**En tu PC:** con Visual Studio 2022 (C++) y Git, ejecuta `BUILD_WINDOWS.bat` desde
"Developer Command Prompt for VS 2022".

## Instalar
Copia la carpeta `FELINO KONTROL.vst3` en `C:\Program Files\Common Files\VST3`.
- **Cubase:** *Studio → VST Plug-in Manager → Rescan*; insértalo en la pista de voz.
- **FL Studio:** *Options → Manage plugins → Find installed plugins*; cárgalo en el canal de voz del Mixer.

## Controles
| Control | Acción |
|---|---|
| CLARIDAD | Campana 3,5 kHz (50 % = plano) |
| NASAL / CARTON | Atenuación en 1 kHz / 400 Hz (0 % = sin efecto) |
| FR / SUB / PESO / AIRE | 1,9 kHz / graves 90 Hz / 190 Hz / agudos 11 kHz (50 % = plano) |
| GATE | Umbral de la puerta |
| DS | Umbral del de-esser (más bajo = más reducción) |
| COMP | Ratio; umbral -18 dB, compensación automática |
| POWER | Ganancia de 0 a 12 dB antes del limitador (techo -0,5 dB) |
| CUT | Dos tiradores: corte de graves y de agudos |
| Engranaje | Restaurar, bypass, tamaño de ventana |

Doble clic restablece un control. Los presets propios se guardan en `%APPDATA%\FelinoKontrol`.
"Vocal Custom" empieza neutro y puedes sobrescribirlo con el botón guardar.

Antes de vender el plugin, revisa la licencia de JUCE (AGPLv3 o comercial).
