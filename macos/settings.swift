// Mosaico — Configurações (mesma organização da versão Windows: Geral · Borda · Atalhos · Sobre)
// e ícone na barra de menus.
import Cocoa
import SwiftUI
import UniformTypeIdentifiers

let mosaicoVersion = "2.0"

// MARK: - Barra de menus
var statusItem: NSStatusItem?
final class MenuTarget: NSObject {
    @objc func openSettings() { showSettings() }
    @objc func togglePause() { actPause(); rebuildMenu() }
    @objc func reload() { applyConfig() }
    @objc func checkUpdates() { checkForUpdates(manual: true) }
    @objc func quit() { NSApp.terminate(nil) }
}
let menuTarget = MenuTarget()
func setupStatusItem() {
    scheduleUpdateChecks()
    let it = NSStatusBar.system.statusItem(withLength: NSStatusItem.squareLength)
    statusItem = it
    updateStatusIcon()
    rebuildMenu()
}
// Ícone com o mesmo degradê da borda, do tamanho dos ícones cheios da barra (como o do Windows App)
func updateStatusIcon() {
    let cfg = NSImage.SymbolConfiguration(pointSize: 17, weight: .semibold)
    guard let sym = NSImage(systemSymbolName: "square.grid.2x2", accessibilityDescription: "Mosaico")?.withSymbolConfiguration(cfg) else { return }
    let size = sym.size
    let img = NSImage(size: size, flipped: false) { rect in
        let cols = borderHex.map { NSColor(cgColor: hexColor($0)) ?? .white }
        NSGradient(colors: cols.count > 1 ? cols : [cols.first ?? .white, cols.first ?? .white])?.draw(in: rect, angle: -45)
        sym.draw(in: rect, from: .zero, operation: .destinationIn, fraction: paused ? 0.4 : 1)
        return true
    }
    img.isTemplate = false
    statusItem?.button?.image = img
}
func rebuildMenu() {
    let m = NSMenu()
    func add(_ t: String, _ sel: Selector, _ key: String = "") {
        let i = NSMenuItem(title: t, action: sel, keyEquivalent: key); i.target = menuTarget; m.addItem(i)
    }
    let title = NSMenuItem(title: paused ? "Mosaico (em pausa)" : "Mosaico", action: nil, keyEquivalent: ""); title.isEnabled = false
    m.addItem(title); m.addItem(.separator())
    add("Configurações…", #selector(MenuTarget.openSettings), ",")
    add(paused ? "Retomar" : "Pausar", #selector(MenuTarget.togglePause))
    add("Recarregar configuração", #selector(MenuTarget.reload))
    add("Procurar atualizações…", #selector(MenuTarget.checkUpdates))
    m.addItem(.separator())
    add("Sair do Mosaico", #selector(MenuTarget.quit))
    statusItem?.menu = m
    updateStatusIcon()
}

// MARK: - Modelo das Configurações
struct Settings: Equatable {
    var gapPx = 10.0, anim = true, animMs = 140.0
    var ffm = false, warp = false, terminal = "Ghostty", startAtLogin = true
    var border = true, borderPx = 3.0, alphaPct = 93.0, borderMs = 120.0, borderInside = true
    var c1 = Color(hex: "33ccff"), c2 = Color(hex: "00ff99")
    var atalhos: [String: Combo?] = [:]
    var ptApps: [String] = []; var ptOnlyFS = false
    static func current() -> Settings {
        var s = Settings()
        s.gapPx = Double(gap); s.anim = animate; s.animMs = animDuration * 1000
        s.ffm = focusFollowsMouse; s.warp = warpCursor; s.terminal = terminalApp; s.startAtLogin = loginEnabled()
        s.border = borderOn; s.borderPx = Double(borderWidth); s.alphaPct = Double(borderAlpha * 100)
        s.borderMs = borderAnimDuration * 1000; s.borderInside = borderGap < 0
        s.c1 = Color(hex: borderHex.first ?? "33ccff"); s.c2 = Color(hex: borderHex.count > 1 ? borderHex[1] : "00ff99")
        for b in binds { s.atalhos[b.id] = bindingOf[b.id] }
        s.ptApps = passThroughApps.sorted(); s.ptOnlyFS = passThroughOnlyFullscreen
        return s
    }
    func save() {
        prefs.set(gapPx, forKey: "gap"); prefs.set(anim, forKey: "animate"); prefs.set(animMs / 1000, forKey: "animDuration")
        prefs.set(ffm, forKey: "focusFollowsMouse"); prefs.set(warp, forKey: "warpCursor"); prefs.set(terminal, forKey: "terminal")
        prefs.set(border, forKey: "border"); prefs.set(borderPx, forKey: "borderWidth"); prefs.set(alphaPct / 100, forKey: "borderAlpha")
        prefs.set(borderMs / 1000, forKey: "borderAnimDuration"); prefs.set(borderInside ? -borderPx : 1.0, forKey: "borderGap")
        prefs.set([c1.hex, c2.hex], forKey: "borderColors")
        var d: [String: String] = [:]
        for b in binds { d[b.id] = (atalhos[b.id] ?? nil).map(comboString) ?? "" }
        prefs.set(d, forKey: "atalhos")
        prefs.set(ptApps, forKey: "passThroughApps"); prefs.set(ptOnlyFS, forKey: "passThroughOnlyFullscreen")
        if startAtLogin != loginEnabled() { setLogin(startAtLogin) }
        applyConfig()
    }
}

// Arranque automático: o LaunchAgent pt.bruno.mosaico (ativado/desativado no launchd)
func loginEnabled() -> Bool {
    let p = Process(); p.executableURL = URL(fileURLWithPath: "/bin/launchctl"); p.arguments = ["print-disabled", "gui/\(getuid())"]
    let pipe = Pipe(); p.standardOutput = pipe; try? p.run(); p.waitUntilExit()
    let out = String(data: pipe.fileHandleForReading.readDataToEndOfFile(), encoding: .utf8) ?? ""
    return !out.contains("\"pt.bruno.mosaico\" => disabled") && !out.contains("\"pt.bruno.mosaico\" => true")
}
func setLogin(_ on: Bool) {
    let p = Process(); p.executableURL = URL(fileURLWithPath: "/bin/launchctl")
    p.arguments = [on ? "enable" : "disable", "gui/\(getuid())/pt.bruno.mosaico"]; try? p.run(); p.waitUntilExit()
}

extension Color {
    init(hex: String) { let c = NSColor(cgColor: hexColor(hex)) ?? .white; self.init(nsColor: c) }
    var hex: String {
        let c = NSColor(self).usingColorSpace(.sRGB) ?? .white
        return String(format: "%02x%02x%02x", Int(c.redComponent * 255), Int(c.greenComponent * 255), Int(c.blueComponent * 255))
    }
}

// Nomes das teclas pelo que está gravado no Ducky (Win = Control do Mac, Ctrl = Command)
func keyName(_ k: UInt16) -> String {
    let names: [UInt16: String] = [123: "←", 124: "→", 125: "↓", 126: "↑", 36: "Enter", 49: "Espaço", 48: "Tab", 53: "Esc",
        51: "Backspace", 117: "Delete", 115: "Home", 119: "End", 116: "PgUp", 121: "PgDn", 44: "-", 33: "+", 24: "«", 43: ",", 47: ".",
        27: "'", 41: "Ç", 39: "º", 30: "´", 42: "~", 50: "\\", 10: "<"]
    if let n = names[k] { return n }
    let letters: [UInt16: String] = [0: "A", 11: "B", 8: "C", 2: "D", 14: "E", 3: "F", 5: "G", 4: "H", 34: "I", 38: "J", 40: "K", 37: "L",
        46: "M", 45: "N", 31: "O", 35: "P", 12: "Q", 15: "R", 1: "S", 17: "T", 32: "U", 9: "V", 13: "W", 7: "X", 16: "Y", 6: "Z",
        29: "0", 18: "1", 19: "2", 20: "3", 21: "4", 23: "5", 22: "6", 26: "7", 28: "8", 25: "9"]
    if let l = letters[k] { return l }
    let fkeys: [UInt16: Int] = [122: 1, 120: 2, 99: 3, 118: 4, 96: 5, 97: 6, 98: 7, 100: 8, 101: 9, 109: 10, 103: 11, 111: 12]
    if let f = fkeys[k] { return "F\(f)" }
    return "#\(k)"
}
func comboParts(_ c: Combo) -> [String] {
    var p: [String] = []
    if c.mods & MWIN != 0 { p.append("Win") }; if c.mods & MCTRL != 0 { p.append("Ctrl") }
    if c.mods & MALT != 0 { p.append("Alt") }; if c.mods & MSHIFT != 0 { p.append("Shift") }
    p.append(keyName(c.key)); return p
}

// MARK: - Janela
final class SettingsModel: ObservableObject {
    @Published var s = Settings.current()
    @Published var saved = Settings.current()
    @Published var status = ""
    @Published var capturing: String?
    var monitor: Any?
    var dirty: Bool { s != saved }
    func reload() { s = Settings.current(); saved = s }
    func startCapture(_ id: String) {
        stopCapture(); capturing = id; recordingShortcut = true
        status = "Prime o novo atalho para «\(binds.first { $0.id == id }?.label ?? "")»…  (Esc cancela)"
        monitor = NSEvent.addLocalMonitorForEvents(matching: .keyDown) { [weak self] e in
            guard let self = self, let id = self.capturing else { return e }
            if e.keyCode == 53 { self.stopCapture(); self.status = "Cancelado."; return nil }
            var m: UInt8 = 0
            let f = e.modifierFlags
            if f.contains(.control) { m |= MWIN }; if f.contains(.command) { m |= MCTRL }
            if f.contains(.option) { m |= MALT }; if f.contains(.shift) { m |= MSHIFT }
            if m == 0 { self.status = "Tem de incluir Win, Ctrl, Alt ou Shift."; return nil }
            let c = Combo(mods: m, key: e.keyCode)
            if let other = binds.first(where: { $0.id != id && (self.s.atalhos[$0.id] ?? nil) == c }) {
                self.s.atalhos[other.id] = .some(nil)
                self.status = "Atalho mudado. «\(other.label)» ficou sem atalho."
            } else { self.status = "Atalho mudado. Carrega em Guardar para aplicar." }
            self.s.atalhos[id] = .some(c)
            self.stopCapture(); return nil
        }
    }
    func stopCapture() {
        if let m = monitor { NSEvent.removeMonitor(m) }; monitor = nil; capturing = nil; recordingShortcut = false
    }
}

enum Page: String, CaseIterable, Identifiable {
    case geral = "Geral", borda = "Borda", atalhos = "Atalhos", sobre = "Sobre"
    var id: String { rawValue }
    var icon: String {
        switch self { case .geral: "gearshape"; case .borda: "square.dashed"; case .atalhos: "keyboard"; case .sobre: "info.circle" }
    }
}

struct Card<Content: View>: View {
    let title: String; let sub: String?; @ViewBuilder let content: Content
    var body: some View {
        HStack(alignment: .center, spacing: 16) {
            VStack(alignment: .leading, spacing: 2) {
                Text(title).font(.body)
                if let sub = sub { Text(sub).font(.caption).foregroundStyle(.secondary) }
            }
            Spacer(minLength: 12)
            content
        }
        .padding(.horizontal, 16).padding(.vertical, 12)
        .background(RoundedRectangle(cornerRadius: 10).fill(Color(nsColor: .controlBackgroundColor)))
    }
}
struct Head: View { let t: String; var body: some View { Text(t).font(.headline).padding(.top, 14).padding(.bottom, 2) } }

struct SliderRow: View {
    let title: String; let sub: String?; @Binding var v: Double; let range: ClosedRange<Double>; let step: Double; let unit: String; var off = false
    var body: some View {
        Card(title: title, sub: sub) {
            Slider(value: $v, in: range, step: step).frame(width: 220).disabled(off)
            Text("\(Int(v)) \(unit)").monospacedDigit().frame(width: 64, alignment: .trailing).foregroundStyle(off ? .tertiary : .primary)
        }
    }
}
struct ToggleRow: View {
    let title: String; let sub: String?; @Binding var on: Bool
    var body: some View { Card(title: title, sub: sub) { Toggle("", isOn: $on).toggleStyle(.switch).labelsHidden() } }
}

let presets: [(String, String, String)] = [("Hyprland", "33ccff", "00ff99"), ("Tokyo Night", "7aa2f7", "bb9af7"),
    ("Catppuccin", "cba6f7", "f5c2e7"), ("Gruvbox", "fabd2f", "fe8019"), ("Nord", "88c0d0", "81a1c1"),
    ("Rosé Pine", "ebbcba", "c4a7e7"), ("Everforest", "a7c080", "83c092"), ("Branco", "ffffff", "d0d0d0")]

struct SettingsView: View {
    @ObservedObject var m: SettingsModel
    @State var page: Page = .geral
    var body: some View {
        NavigationSplitView {
            List(Page.allCases, selection: Binding(get: { page }, set: { page = $0 ?? .geral })) { p in
                Label(p.rawValue, systemImage: p.icon).tag(p)
            }
            .navigationSplitViewColumnWidth(170)
        } detail: {
            VStack(spacing: 0) {
                ScrollView { VStack(alignment: .leading, spacing: 8) { content }.padding(24).frame(maxWidth: 760, alignment: .leading) }
                Divider()
                HStack {
                    Text(m.status).font(.callout).foregroundStyle(.secondary).lineLimit(1)
                    Spacer()
                    Button(m.dirty ? "Descartar" : "Fechar") {
                        if m.dirty { m.stopCapture(); m.reload(); m.status = "Alterações descartadas." } else { settingsWindow?.close() }
                    }
                    Button("Guardar") { m.stopCapture(); m.s.save(); m.saved = m.s; m.status = "Guardado e aplicado." }
                        .keyboardShortcut(.defaultAction).disabled(!m.dirty)
                }.padding(14)
            }
            .navigationTitle(page.rawValue)
        }
        .frame(minWidth: 560, minHeight: 420)
    }

    @ViewBuilder var content: some View {
        switch page {
        case .geral:
            Head(t: "Janelas")
            SliderRow(title: "Espaço entre janelas", sub: "Margem entre as janelas e à volta do ecrã.", v: $m.s.gapPx, range: 0...40, step: 1, unit: "px")
            ToggleRow(title: "Animações das janelas", sub: "Movimento suave ao abrir, fechar e reorganizar.", on: $m.s.anim)
            SliderRow(title: "Duração das animações", sub: "Mais baixo é mais rápido.", v: $m.s.animMs, range: 50...400, step: 10, unit: "ms", off: !m.s.anim)
            Head(t: "Rato e foco")
            ToggleRow(title: "Foco segue o rato", sub: "A janela por baixo do ponteiro fica ativa.", on: $m.s.ffm)
            ToggleRow(title: "Levar o ponteiro com o foco", sub: "Ao mudar de janela pelo teclado, o ponteiro vai para o centro dela.", on: $m.s.warp)
            Head(t: "Aplicações sem atalhos do Mosaico")
            Text("Com estas apps à frente, os atalhos Win+… vão diretos para elas (ex.: Remote Desktop, Partilha de Ecrã).").font(.callout).foregroundStyle(.secondary)
            ToggleRow(title: "Só quando estão em ecrã inteiro", sub: "Desligado: sempre que a app está à frente.", on: $m.s.ptOnlyFS)
            ForEach(m.s.ptApps, id: \.self) { bid in
                Card(title: appName(bid), sub: bid) {
                    Button { m.s.ptApps.removeAll { $0 == bid } } label: { Image(systemName: "minus.circle") }.buttonStyle(.borderless)
                }
            }
            Card(title: "Adicionar aplicação…", sub: "Escolhe uma app na pasta Aplicações.") {
                Button("Escolher…") {
                    let p = NSOpenPanel(); p.allowedContentTypes = [.applicationBundle]; p.directoryURL = URL(fileURLWithPath: "/Applications")
                    p.allowsMultipleSelection = true
                    if p.runModal() == .OK {
                        for u in p.urls { if let id = Bundle(url: u)?.bundleIdentifier, !m.s.ptApps.contains(id) { m.s.ptApps.append(id) } }
                    }
                }
            }
            Head(t: "Sistema")
            Card(title: "Terminal", sub: "Programa aberto pelo atalho do terminal.") {
                TextField("Ghostty", text: $m.s.terminal).textFieldStyle(.roundedBorder).frame(width: 260)
            }
            ToggleRow(title: "Iniciar com o macOS", sub: "Arranca sozinho ao entrar na sessão.", on: $m.s.startAtLogin)
        case .borda:
            Head(t: "Borda da janela ativa")
            ToggleRow(title: "Mostrar borda", sub: "Contorno com gradiente na janela que tem o foco.", on: $m.s.border)
            SliderRow(title: "Espessura", sub: nil, v: $m.s.borderPx, range: 1...8, step: 1, unit: "px", off: !m.s.border)
            SliderRow(title: "Opacidade", sub: nil, v: $m.s.alphaPct, range: 20...100, step: 1, unit: "%", off: !m.s.border)
            SliderRow(title: "Duração da animação", sub: "Tempo da borda a passar de uma janela para outra.", v: $m.s.borderMs, range: 0...400, step: 10, unit: "ms", off: !m.s.border)
            ToggleRow(title: "Por dentro da janela", sub: "Desenhada sobre a linha exterior, sem a janela parecer maior.", on: $m.s.borderInside)
            Head(t: "Cores")
            Card(title: "Conjuntos", sub: "Gradientes prontos a usar.") {
                LazyVGrid(columns: Array(repeating: GridItem(.fixed(34), spacing: 8), count: 8), spacing: 8) {
                    ForEach(presets, id: \.0) { p in
                        Button { m.s.c1 = Color(hex: p.1); m.s.c2 = Color(hex: p.2) } label: {
                            RoundedRectangle(cornerRadius: 7)
                                .fill(LinearGradient(colors: [Color(hex: p.1), Color(hex: p.2)], startPoint: .topLeading, endPoint: .bottomTrailing))
                                .frame(width: 34, height: 34)
                        }.buttonStyle(.plain).help(p.0)
                    }
                }
            }
            Card(title: "Personalizadas", sub: "Clica numa cor para a escolher.") {
                ColorPicker("", selection: $m.s.c1, supportsOpacity: false).labelsHidden()
                ColorPicker("", selection: $m.s.c2, supportsOpacity: false).labelsHidden()
                RoundedRectangle(cornerRadius: 8).strokeBorder(LinearGradient(colors: [m.s.c1, m.s.c2], startPoint: .topLeading, endPoint: .bottomTrailing), lineWidth: max(2, m.s.borderPx))
                    .frame(width: 90, height: 52).opacity(m.s.alphaPct / 100)
            }
        case .atalhos:
            Text("Clica num atalho para o mudar. Tem de incluir Win, Ctrl, Alt ou Shift.").font(.callout).foregroundStyle(.secondary)
            ForEach(["Janelas", "Desktops", "Mosaico e aplicações"], id: \.self) { g in
                Head(t: g)
                ForEach(binds.filter { $0.group == g }, id: \.id) { b in shortcutRow(b) }
            }
            Head(t: "Do macOS (não mudam aqui)")
            Card(title: "Desktops: anterior / seguinte", sub: "Definições › Teclado › Atalhos › Mission Control") { keycaps(["Ctrl", "Alt", "←"]); keycaps(["→"]) }
            Card(title: "Ir para o desktop 1…9", sub: nil) { keycaps(["Win", "1…9"]) }
            Card(title: "Spotlight (lançador)", sub: nil) { keycaps(["Ctrl", "Espaço"]) }
        case .sobre:
            HStack(spacing: 18) {
                Image(systemName: "rectangle.split.2x2.fill").font(.system(size: 54))
                    .foregroundStyle(LinearGradient(colors: [m.s.c1, m.s.c2], startPoint: .topLeading, endPoint: .bottomTrailing))
                VStack(alignment: .leading) {
                    Text("Mosaico").font(.largeTitle)
                    Text("Versão \(mosaicoVersion)  ·  Janelas em mosaico ao estilo Hyprland, para macOS").foregroundStyle(.secondary)
                }
            }.padding(.vertical, 8)
            Head(t: "Ficheiros")
            Card(title: "Registo (log)", sub: "~/Library/Logs/mosaico.log") { Button("Abrir") { open(NSHomeDirectory() + "/Library/Logs/mosaico.log", app: "Console") } }
            Card(title: "Pasta do Mosaico", sub: "~/Library/Application Support/Mosaico") { Button("Abrir pasta") { open(NSHomeDirectory() + "/Library/Application Support/Mosaico") } }
            Head(t: "Predefinições")
            Card(title: "Repor tudo", sub: "Volta às opções e atalhos de origem. Só fica gravado ao carregar em Guardar.") {
                Button("Repor") {
                    var d = Settings(); d.startAtLogin = m.s.startAtLogin; d.ptApps = defaultPassThrough
                    for b in binds { d.atalhos[b.id] = b.def }
                    m.s = d; m.status = "Tudo reposto. Carrega em Guardar para aplicar."
                }
            }
        }
    }

    func open(_ path: String, app: String? = nil) {
        let p = Process(); p.executableURL = URL(fileURLWithPath: "/usr/bin/open")
        p.arguments = (app.map { ["-a", $0] } ?? []) + [path]; try? p.run()
    }
    func keycaps(_ parts: [String]) -> some View {
        HStack(spacing: 4) {
            ForEach(Array(parts.enumerated()), id: \.offset) { _, k in
                Text(k).font(.system(.callout, design: .rounded).weight(.medium))
                    .padding(.horizontal, 8).padding(.vertical, 3)
                    .background(RoundedRectangle(cornerRadius: 6).fill(Color(nsColor: .quaternaryLabelColor)))
            }
        }
    }
    @ViewBuilder func shortcutRow(_ b: Bind) -> some View {
        let cur = m.s.atalhos[b.id] ?? nil
        Card(title: b.label, sub: nil) {
            Button { m.startCapture(b.id) } label: {
                if m.capturing == b.id { Text("Prime o novo atalho…").foregroundStyle(.tint) }
                else if let c = cur { keycaps(comboParts(c)) } else { Text("Sem atalho").foregroundStyle(.secondary) }
            }.buttonStyle(.plain)
            Menu {
                Button("Repor o de origem") { m.s.atalhos[b.id] = .some(b.def); m.status = "Reposto o atalho de origem." }
                Button("Remover atalho") { m.s.atalhos[b.id] = .some(nil); m.status = "«\(b.label)» ficou sem atalho." }
            } label: { Image(systemName: "ellipsis.circle") }.menuStyle(.borderlessButton).frame(width: 28)
        }
    }
}

func appName(_ bundleID: String) -> String {
    if let u = NSWorkspace.shared.urlForApplication(withBundleIdentifier: bundleID) { return FileManager.default.displayName(atPath: u.path).replacingOccurrences(of: ".app", with: "") }
    return bundleID
}
var settingsWindow: NSWindow?
let settingsModel = SettingsModel()
func showSettings() {
    settingsModel.reload(); settingsModel.status = ""
    if settingsWindow == nil {
        let w = NSWindow(contentRect: NSRect(x: 0, y: 0, width: 900, height: 660),
                         styleMask: [.titled, .closable, .miniaturizable, .resizable, .fullSizeContentView], backing: .buffered, defer: false)
        w.title = "Configurações do Mosaico"; w.isReleasedWhenClosed = false
        w.acceptsMouseMovedEvents = true   // para o "foco segue o rato" funcionar também com as Configurações à frente
        w.contentViewController = NSHostingController(rootView: SettingsView(m: settingsModel))
        w.center()
        settingsWindow = w
        NotificationCenter.default.addObserver(forName: NSWindow.willCloseNotification, object: w, queue: .main) { _ in
            DispatchQueue.main.asyncAfter(deadline: .now() + 0.15) { retile() }   // as outras janelas voltam a ocupar o espaço
        }
        // a própria janela avisa cada movimento durante o arrasto: a borda acompanha-a ao frame
        NotificationCenter.default.addObserver(forName: NSWindow.didMoveNotification, object: w, queue: .main) { _ in
            guard CGWindowID(w.windowNumber) == borderTarget else { return }
            let f = w.frame
            let r = CGRect(x: f.minX, y: primaryHeight() - f.maxY, width: f.width, height: f.height)
            borderNow = r; showBorder(r)
        }
    }
    NSApp.activate(ignoringOtherApps: true)
    settingsWindow?.makeKeyAndOrderFront(nil)
    scheduleRetile(0.15)   // entra no mosaico como as outras janelas
}


// MARK: - Atualizações (GitHub Releases)
// Repositório configurável: defaults write pt.bruno.mosaico updateRepo bfcavaco/mosaico
// Cada release tem a tag "vX.Y" e um ficheiro "Mosaico-mac.zip" com o Mosaico.app lá dentro.
var updateRepo: String { prefs.string(forKey: "updateRepo") ?? "bfcavaco/mosaico" }
func versionNewer(_ a: String, than b: String) -> Bool {
    let pa = a.trimmingCharacters(in: CharacterSet(charactersIn: "vV")).split(separator: ".").map { Int($0) ?? 0 }
    let pb = b.split(separator: ".").map { Int($0) ?? 0 }
    for i in 0..<max(pa.count, pb.count) { let x = i < pa.count ? pa[i] : 0, y = i < pb.count ? pb[i] : 0; if x != y { return x > y } }
    return false
}
func alert(_ title: String, _ text: String, _ buttons: [String] = ["OK"]) -> Int {
    NSApp.activate(ignoringOtherApps: true)
    let a = NSAlert(); a.messageText = title; a.informativeText = text
    buttons.forEach { a.addButton(withTitle: $0) }
    a.window.level = .floating            // fica por cima de todas as janelas
    return a.runModal().rawValue - NSApplication.ModalResponse.alertFirstButtonReturn.rawValue
}
func checkForUpdates(manual: Bool) {
    guard let url = URL(string: "https://api.github.com/repos/\(updateRepo)/releases?per_page=20") else { return }
    var req = URLRequest(url: url); req.setValue("application/vnd.github+json", forHTTPHeaderField: "Accept"); req.timeoutInterval = 15
    URLSession.shared.dataTask(with: req) { data, resp, _ in
        let code = (resp as? HTTPURLResponse)?.statusCode ?? 0
        // o release mais recente que tenha versão para Mac (os do Windows são ignorados)
        let list = (data.flatMap { try? JSONSerialization.jsonObject(with: $0) as? [[String: Any]] }) ?? []
        let j = list.first { r in ((r["assets"] as? [[String: Any]]) ?? []).contains { ($0["name"] as? String)?.lowercased().contains("mac") == true } } ?? [:]
        guard code == 200, let tag = j["tag_name"] as? String else {
            DispatchQueue.main.async { if manual { _ = alert("Procurar atualizações", "Não foi possível verificar (\(updateRepo), resposta \(code)). Ainda não há versões publicadas ou o repositório não é público.") } }
            return
        }
        let assets = (j["assets"] as? [[String: Any]]) ?? []
        let zip = assets.first { ($0["name"] as? String)?.lowercased().contains("mac") == true }?["browser_download_url"] as? String
        DispatchQueue.main.async {
            guard versionNewer(tag, than: mosaicoVersion), let zip = zip, let zu = URL(string: zip) else {
                if manual { _ = alert("Mosaico está atualizado", "Tens a versão \(mosaicoVersion), que é a mais recente.") }
                return
            }
            let notes = (j["body"] as? String).map { "\n\n" + $0.prefix(600) } ?? ""
            if alert("Nova versão do Mosaico: \(tag)", "Tens a \(mosaicoVersion).\(notes)", ["Atualizar", "Mais tarde"]) == 0 { installUpdate(zu) }
        }
    }.resume()
}
func installUpdate(_ url: URL) {
    URLSession.shared.downloadTask(with: url) { file, _, err in
        guard let file = file else { DispatchQueue.main.async { _ = alert("Atualização falhou", err?.localizedDescription ?? "Sem ficheiro.") }; return }
        let tmp = FileManager.default.temporaryDirectory.appendingPathComponent("mosaico-update-\(UUID().uuidString)")
        try? FileManager.default.createDirectory(at: tmp, withIntermediateDirectories: true)
        let zipPath = tmp.appendingPathComponent("m.zip"); try? FileManager.default.moveItem(at: file, to: zipPath)
        let u = Process(); u.executableURL = URL(fileURLWithPath: "/usr/bin/ditto"); u.arguments = ["-x", "-k", zipPath.path, tmp.path]
        try? u.run(); u.waitUntilExit()
        guard let newApp = (try? FileManager.default.contentsOfDirectory(at: tmp, includingPropertiesForKeys: nil))?.first(where: { $0.pathExtension == "app" }) else {
            DispatchQueue.main.async { _ = alert("Atualização falhou", "O ficheiro descarregado não tem o Mosaico.app.") }; return
        }
        let dest = URL(fileURLWithPath: NSHomeDirectory() + "/Applications/Mosaico.app")
        let backup = URL(fileURLWithPath: NSHomeDirectory() + "/Applications/Mosaico.app.anterior")
        try? FileManager.default.removeItem(at: backup)
        try? FileManager.default.moveItem(at: dest, to: backup)
        do { try FileManager.default.moveItem(at: newApp, to: dest) } catch {
            try? FileManager.default.moveItem(at: backup, to: dest)
            DispatchQueue.main.async { _ = alert("Atualização falhou", error.localizedDescription) }; return
        }
        log("atualizado a partir de \(url.lastPathComponent); a reiniciar")
        let k = Process(); k.executableURL = URL(fileURLWithPath: "/bin/launchctl"); k.arguments = ["kickstart", "-k", "gui/\(getuid())/pt.bruno.mosaico"]
        try? k.run()
    }.resume()
}
// verificação automática uma vez por dia (e 1 min depois de arrancar)
func scheduleUpdateChecks() {
    DispatchQueue.main.asyncAfter(deadline: .now() + 60) { checkForUpdates(manual: false) }
    Timer.scheduledTimer(withTimeInterval: 24 * 3600, repeats: true) { _ in checkForUpdates(manual: false) }
}
