# Avisos de terceiros

| Componente | Uso | Licença |
|---|---|---|
| [JUCE](https://github.com/juce-framework/JUCE) | Plugin VST3 | AGPLv3 |
| [VST3 SDK](https://github.com/steinbergmedia/vst3sdk) (incluído no JUCE) | Plugin VST3 | MIT |
| [OBS Studio / libobs](https://github.com/obsproject/obs-studio) | Plugin do OBS | GPLv2 ou mais nova |
| [Qt 6](https://www.qt.io) (o que já vem com o OBS) | Janela do plugin no OBS | LGPLv3 |
| [NDI SDK](https://ndi.video) | Transporte pela rede | Proprietária, da Vizrt NDI AB |

VST é marca registrada da Steinberg Media Technologies GmbH.

## NDI SDK
O projeto usa os arquivos de interface do NDI SDK e carrega, em tempo de execução, a biblioteca redistribuível oficial do NDI.

NDI® é marca registrada da Vizrt NDI AB. Este projeto não é afiliado, patrocinado nem certificado pela Vizrt NDI AB.

Os arquivos `Processing.NDI.*.h` em `src/third_party/ndi/include` conservam os avisos originais de copyright e licença. O uso do SDK e do runtime segue os termos do NDI: https://ndi.link/ndisdk_license

O runtime é distribuído apenas como parte do ZL Link. Não é permitido modificá-lo, fazer engenharia reversa nele nem redistribuí-lo separadamente.

Origem dos cabeçalhos: https://github.com/DistroAV/DistroAV/tree/master/lib/ndi
