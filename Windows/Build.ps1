$ErrorActionPreference = 'Stop'
Push-Location -LiteralPath $PSScriptRoot
try {
    & "$env:WINDIR\Microsoft.NET\Framework64\v4.0.30319\csc.exe" /nologo /codepage:65001 /platform:x64 /target:winexe /optimize+ /r:System.Management.dll /r:System.Windows.Forms.dll /r:System.Drawing.dll /win32icon:Reaction.ico /out:..\EMGBackground.exe Controller.cs
    if ($LASTEXITCODE) {throw 'Build failed'}
} finally { Pop-Location }
