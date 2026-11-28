# Mosaico

Gestor de janelas em mosaico (tiling) ao estilo Hyprland/Omarchy, para **macOS** e **Windows**.

- Janelas organizadas automaticamente em mosaico por monitor, com espaços e animações
- Borda em degradê na janela com foco
- Atalhos com a tecla Windows (Super): Win+setas foco, Ctrl+Win+setas trocar, Win+W fechar, Win+Q terminar app, Win+T flutuar, Win+F ecrã inteiro…
- Configurações próprias (ícone na barra de menus / bandeja) e atualização automática

## Instalar
Descarrega a versão mais recente em **Releases**:
- **macOS:** `Mosaico-mac.zip` → descomprime e move o `Mosaico.app` para `Aplicações`; na primeira vez autoriza em Definições › Privacidade e Segurança › Acessibilidade.
- **Windows:** `Mosaico-windows.zip` → ver o LEIA-ME incluído.

As atualizações seguintes aparecem sozinhas na app ("Procurar atualizações…").

## Código-fonte
- `macos/` — Swift (AppKit + SwiftUI). Compilar: `cd macos && ./build.sh && ./install.sh` (precisa das Command Line Tools do Xcode).
- `windows/` — C++ (Win32). Compilar com `compilar.cmd` (ver `LEIA-ME.txt`).
- Licença: MIT.
