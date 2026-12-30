# Gera o instalador em packaging\build. Compile antes o VST3 (build-vst3) e o plugin do OBS (build-obs).
$ErrorActionPreference = 'Stop'
python -I "$PSScriptRoot\lateral.py" 0.1.0
if ($LASTEXITCODE) { throw 'Falha ao gerar a lateral' }
& "$env:LOCALAPPDATA\Programs\Inno Setup 6\ISCC.exe" /Qp "$PSScriptRoot\zl-link.iss"
if ($LASTEXITCODE) { throw 'Falha ao compilar o instalador' }
