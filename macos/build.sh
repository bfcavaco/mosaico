#!/bin/zsh
# Compila o Mosaico e instala em ~/Applications/Mosaico.app
# Assinatura: por omissão "ad-hoc" (-). Com um certificado teu, a permissão de Acessibilidade
# mantém-se entre recompilações: MOSAICO_SIGN_IDENTITY="<SHA-1 do certificado>" ./build.sh
set -e
cd "${0:A:h}"
APP="$HOME/Applications/Mosaico.app"
mkdir -p "$APP/Contents/MacOS" "$APP/Contents/Resources"
cp Info.plist "$APP/Contents/Info.plist"; cp Mosaico.icns "$APP/Contents/Resources/"
swiftc -O main.swift settings.swift -o "$APP/Contents/MacOS/Mosaico"
codesign --force --sign "${MOSAICO_SIGN_IDENTITY:--}" --identifier pt.bruno.mosaico "$APP"
launchctl kickstart -k "gui/$UID/pt.bruno.mosaico" 2>/dev/null || true
echo "instalado em $APP"
