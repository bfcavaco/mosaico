#!/bin/zsh
# Arranque automático ao entrar na sessão (LaunchAgent)
set -e
P="$HOME/Library/LaunchAgents/pt.bruno.mosaico.plist"
cat > "$P" <<PL
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
  <key>Label</key><string>pt.bruno.mosaico</string>
  <key>ProgramArguments</key><array><string>$HOME/Applications/Mosaico.app/Contents/MacOS/Mosaico</string></array>
  <key>RunAtLoad</key><true/><key>KeepAlive</key><true/><key>ThrottleInterval</key><integer>5</integer>
  <key>ProcessType</key><string>Interactive</string>
  <key>StandardErrorPath</key><string>$HOME/Library/Logs/mosaico.log</string>
</dict></plist>
PL
launchctl bootstrap "gui/$UID" "$P" 2>/dev/null || launchctl kickstart -k "gui/$UID/pt.bruno.mosaico"
echo "Mosaico arranca com a sessão. Autoriza-o em Definições › Privacidade e Segurança › Acessibilidade."
