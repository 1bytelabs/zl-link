# ZL Link

<picture>
  <img src="assets/capa.png" alt="ZL Link — 1Byte Labs">
</picture>

Envie áudio e imagem entre computadores pela rede local: do Reaper (ou outro programa com VST3) para o OBS, de um OBS para outro, ou entre dois Reapers.

Gratuito e de código aberto.

**[Baixar o instalador](https://github.com/1bytelabs/zl-link/releases/latest)** · [Apoiar o projeto](https://livepix.gg/1bytelabs) · [1bytelabs.com.br](https://1bytelabs.com.br)

## O que faz
- Plugin VST3 que envia ou recebe áudio, com medidor de sinal e volume próprio
- No OBS, **Ferramentas → ZL Link** envia a tela ao vivo e o áudio mixado, em sincronia
- No OBS, a fonte **ZL Link** recebe imagem e áudio, e o filtro **ZL Link** envia uma única fonte
- Até 16 canais, com reconexão automática
- Instalador único, que também libera o firewall em redes particulares

## Telas
![O envio no OBS e o plugin VST3 no Reaper](assets/plugins.png)

![No OBS: a fonte que recebe e o filtro que envia](assets/obs.png)

## Requisitos
- Windows 10 ou 11, 64 bits
- OBS Studio 32 ou mais novo (para o plugin do OBS)
- Os computadores precisam estar na mesma rede local. O recomendado é usar cabo de rede; no Wi-Fi, o recomendado é a rede de 5 GHz.

O instalador ainda não tem assinatura digital: o Windows pode mostrar o aviso "O Windows protegeu o computador". Baixe somente pela página de versões deste repositório.

No Reaper, ao receber em uma faixa sem som próprio, arme a faixa: assim o Reaper não fecha o áudio quando fica em segundo plano.

## Compilar
Precisa do Visual Studio 2022 (C++), do CMake e, para o instalador, do Inno Setup 6.

O runtime do NDI não fica no repositório. Coloque `Processing.NDI.Lib.x64.dll`, do [NDI SDK](https://ndi.video), em `third_party/ndi/runtime/`.

```powershell
cmake -S plugins/vst3 -B build-vst3 -A x64
```
```powershell
cmake --build build-vst3 --config Release
```

O plugin do OBS precisa de `libobs`, `obs-frontend-api` e do Qt 6 do [obs-deps](https://github.com/obsproject/obs-deps), informados em `CMAKE_PREFIX_PATH`:

```powershell
cmake -S plugins/obs -B build-obs -A x64 "-DCMAKE_PREFIX_PATH=<pastas do kit do OBS>"
```
```powershell
cmake --build build-obs --config Release
```

O script `packaging/build.ps1` gera o instalador; o desenho da lateral usa o kit de marca da 1Byte Labs, que não faz parte deste repositório.

## Licença
[GNU AGPL v3](LICENSE). O plugin do OBS é distribuído sob a [GPL v2 ou mais nova](plugins/obs/LICENSE). O NDI é um componente proprietário à parte, com termos próprios. Veja [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

NDI® é marca registrada da Vizrt NDI AB. Este projeto não é afiliado, patrocinado nem certificado pela Vizrt. [ndi.video](https://ndi.video)

## Nome e logo
O nome "ZL Link", a logo ZL e a marca 1Byte Labs pertencem à 1Byte Labs e **não fazem parte das licenças do código (GNU AGPL v3 e, no plugin do OBS, GPL v2 ou mais nova)**. O código pode ser usado, modificado e distribuído conforme essas licenças, mas uma versão modificada precisa usar outro nome e outra logo, sem dar a entender que é oficial. Compartilhar o instalador oficial, sem alterações, é permitido.

Os componentes de terceiros, como o NDI, o JUCE, o OBS Studio e o Qt, mantêm as próprias licenças e marcas. Veja [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
