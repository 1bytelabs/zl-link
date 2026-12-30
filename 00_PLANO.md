# ZL Link: plano inicial (29/12/2026)

## O que é
Plugin para enviar e receber áudio e vídeo entre computadores, no estilo de ReaStream, Teleport e NDI.

## Decidido
- Somente rede local.
- Somente Windows por enquanto.
- Gratuito.
- OBS mínimo: 32. O instalador detecta a versão: 32 usa o formato antigo, 33+ o novo; abaixo de 32 não instala o plugin do OBS (o VST3 instala).
- No OBS portátil, a pessoa escolhe a pasta do OBS no instalador.
- Cada instância escolhe entre enviar e receber.
- Reaper (e outros DAWs): áudio. OBS: áudio e vídeo.

## Usos principais
- Igreja: mix da mesa no Reaper em um PC, enviada para o OBS do PC da live.
- Streamer: imagem e áudio do OBS de um PC para o OBS de um notebook.

## Estrutura proposta
Um instalador, duas peças, com o mesmo motor de rede:
- VST3 para Reaper e outros DAWs (áudio).
- Plugin nativo do OBS (áudio e vídeo), sem depender de VST dentro do OBS.

## Etapas
1. Áudio entre dois VST3 na rede local.
2. Plugin do OBS com áudio, conversando com o VST3.
3. Vídeo entre dois OBS.
4. Instalador (padrão ZL em `Marca_ZL\Padrao_Instalador`).

## Observações
- Filtros VST3 nativos entraram no OBS 33.1.0-beta1 (pré-lançamento); a estável vista em 29/12/2026 era a 33.0.3, sem VST3. Fonte: https://github.com/obsproject/obs-studio/releases/tag/33.1.0-beta1
- Logo do ZL Link ainda não existe em `Marca_ZL`.

## Base do código (decidido em 29/12/2026)
- Parte do repositório `1bytelabs/1bytelabs-audio` (1Byte Labs Audio 0.4.1), trazido com o histórico. Esse repositório será excluído depois que o ZL Link existir.
- Transporte continua sendo NDI. O ZL Transmitter já traz o aviso de marca (`app\MainWindow.xaml.cs`) e a DLL (`app\lib`); usar o mesmo aviso e conferir os termos do SDK antes de distribuir.
- Antes de excluir o repositório antigo: as releases publicadas não vêm no histórico do git.

## Estado em 29/12/2026
- VST3 0.1.0 em `plugins/vst3` (JUCE, o mesmo do ZL Play). Teste de ida e volta com NDI real na própria máquina passou.
- Testado no Reaper entre dois PCs, nos dois sentidos. O envio exigiu liberar o firewall.
- Reaper: para receber, armar a faixa do ZL Link (testado: com a faixa armada o áudio segue com o Reaper em segundo plano). Só uma dica no manual; o plugin não mexe nas preferências do Reaper.
- Falta: logo em `Marca_ZL`; cartão de atualizações da aba Sobre; plugin do OBS; instalador.
- Compilar: `cmake -S plugins/vst3 -B build-vst3 -A x64`, depois `cmake --build build-vst3 --config Release`.
- `third_party/ndi/runtime/Processing.NDI.Lib.x64.dll` fica fora do git (copiada do ZL Transmitter).

## Estabilidade (29/12/2026)
- Recepção passou a usar `recv_capture_v3` com fila e reamostragem próprias (folga de um bloco + 80 ms), no lugar do FrameSync. Conecta só pelo nome e recria o receptor após 5 s sem conexão.
- `zllink-stability [s] [bloco envia] [bloco recebe] [ppm]` mede falhas na própria máquina. Falta medir entre os dois PCs.
- O teste `vst2-host` passou a falhar: o NDI simulado dele só tem FrameSync.

## Para depois
- Tela: tirar o contador de falhas e deixar só "Conectado" (pedido em 29/12/2026; não mexer até pedirem). O layout atual do VST3 está aprovado.

## Atualizações (29/12/2026)
- Botão "Procurar atualização" na aba Sobre do VST3 e no plugin do OBS. Basta a pessoa ver ao abrir a janela; sem janelas forçadas. "Baixar" abre a página; nada é instalado sozinho.
- Falta decidir onde publicar o arquivo de versão (site 1bytelabs.com.br ou GitHub).
- Prévia das telas: `marca\rascunho\previa-vst3.svg` (logo petróleo escolhida); aguarda o ok para aplicar.

## Plugin do OBS
- Menu Ferramentas > ZL Link: liga o envio da saída principal (programa; no modo estúdio, o que está ao vivo) com o áudio mixado, sem filtros. Fica salvo e volta ao abrir o OBS.
- Filtro de áudio "ZL Link": para enviar só uma fonte de áudio.
- Fonte "ZL Link": recebe (áudio agora, vídeo depois).

- Estado: plugin 0.1.0 (só áudio) compilado com o libobs 32.0.0; `zllink-obs-test <dll> <data/libobs>` passa. Falta testar no OBS de verdade. A janela do menu Ferramentas usa as propriedades da fonte oculta `zl_link_output`.
- Kit do OBS em `.obs-template/` (fora do git): template oficial com `buildspec.json` em 32.0.0, sem Qt e com `ENABLE_FRONTEND_API=ON`. Arquivos para instalar em `build-obs\dist`.

## Firewall
- O instalador cria a liberação de entrada (portas NDI 5960-5990, TCP e UDP, só rede Particular) e o desinstalador remove.
- Em rede marcada como Pública continua bloqueado: avisar no instalador e no plugin. Não mudar o perfil da rede sem a pessoa pedir.

## Caminhos de instalação (Windows)
- VST3: `C:\Program Files\Common Files\VST3\`
- OBS 33.0+: `C:\ProgramData\obs-studio\plugins\zl-link\zl-link.dll` e `...\zl-link\data\`
- OBS 32: `...\zl-link\bin\64bit\zl-link.dll`; o instalador deve detectar a versão e não deixar as duas cópias.
- OBS portátil: `<pasta do OBS>\plugins\zl-link\` (ignora o ProgramData).
- Fonte: https://obsproject.com/kb/legacy-plugin-developer-info

## Vídeo no plugin do OBS (29/12/2026)
- Áudio testado no OBS real e salvo no commit ea05a34.
- Ferramentas > ZL Link envia imagem (UYVY, resolução de saída do OBS) e áudio; opção "Enviar também a imagem".
- Fonte ZL Link recebe imagem e áudio; a imagem é atrasada o mesmo que a fila de áudio (~90 ms).
- Teste automático com libobs passa em 64x64 e 1080p 30 fps. Falta testar entre os dois PCs: fluidez, sincronia, CPU e 60 fps.

## Instalador (29/12/2026)
- `packaging\build.ps1` gera `packaging\build\ZLLink-Setup-0.1.0.exe` (padrão ZL; substitui o windows.iss antigo).
- VST3 + plugin do OBS (32: bin\64bit; 33+: raiz; portátil: <obs>\plugins), regra de firewall por porta (5960-5990, rede particular) e uma só desinstalação.
- Ainda não executado. Falta testar instalar, desinstalar, OBS 32 e OBS portátil.

- **Pendente (29/12/2026):** ao instalar, a barra de tarefas trava por uns 15 s (relatado pelo usuário; o mesmo acontece no instalador do ZL Transmitter). Causa ainda não investigada.
- Envio pelo menu: a imagem espera o áudio mixado do mesmo instante (até 64 quadros). Falta medir a sincronia entre os dois PCs.
- Janela própria (Qt) no menu Ferramentas do OBS (window.cpp), com envio, medidor, volume, Apoiar e Sobre. Compilar precisa do qt6 do obs-deps em .obs-template\.deps\qt6. Falta testar no OBS real e no 32.
