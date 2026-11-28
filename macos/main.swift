// Mosaico — gestor de janelas em mosaico (tiling) ao estilo Omarchy/Hyprland, feito de raiz.
// Super = tecla Windows do Ducky (no Mac chega como Control, por causa da troca Ctrl<->Cmd).
//
// Atalhos (Super = Win):
//   Super+←/→/↑/↓        foco na janela vizinha (também entre monitores)
//   Super+Shift+setas     trocar a janela com a vizinha
//   Super+W               fechar janela · Super+Q terminar a app (o Finder só fecha a janela)
//   Super+T               flutuante / mosaico
//   Super+F               ecrã inteiro (sem criar Space)
//   Super+J               trocar a orientação da divisão
//   Super+- / Super++     encolher / aumentar a janela
//   Super+Enter           Ghostty · Super+Shift+B Edge · Super+Shift+F Finder
//   Super+Shift+Espaço    pausar / retomar o Mosaico
//   Super+1…9             desktops nativos do macOS (não é tratado aqui)
// Ignora: Windows App (RDP), janelas em ecrã inteiro nativo, diálogos e janelas pequenas.
// Desligar: launchctl bootout gui/$UID/pt.bruno.mosaico
// Afinar (reinicia o Mosaico): defaults write pt.bruno.mosaico gap -float 10

import Cocoa
import ApplicationServices

// MARK: - APIs privadas (não precisam de desligar a proteção do sistema)
@_silgen_name("_AXUIElementGetWindow") func _AXUIElementGetWindow(_ e: AXUIElement, _ id: UnsafeMutablePointer<CGWindowID>) -> AXError
@_silgen_name("CGSMainConnectionID") func CGSMainConnectionID() -> Int32
@_silgen_name("CGSSetWindowTags") func CGSSetWindowTags(_ cid: Int32, _ wid: UInt32, _ tags: UnsafePointer<UInt32>, _ count: Int32) -> Int32
@_silgen_name("CGSManagedDisplayGetCurrentSpace") func CGSManagedDisplayGetCurrentSpace(_ cid: Int32, _ display: CFString) -> UInt64

// MARK: - Configuração
let prefs = UserDefaults.standard
var gap: CGFloat = 10
var floatApps: Set<String> = []
// Apps em que os atalhos do Mosaico ficam desligados (vão diretos para a app). Configurável.
var passThroughApps: Set<String> = []
var passThroughOnlyFullscreen = false
let defaultPassThrough = ["com.microsoft.rdc.macos", "com.apple.ScreenSharing"]
var ptCache: (pid: pid_t, at: Date, val: Bool)?
func isPassThrough() -> Bool {
    guard let app = NSWorkspace.shared.frontmostApplication, passThroughApps.contains(app.bundleIdentifier ?? "") else { return false }
    if !passThroughOnlyFullscreen { return true }
    // só quando a janela da frente está em ecrã inteiro (resultado guardado 0,5 s para não atrasar o teclado)
    if let c = ptCache, c.pid == app.processIdentifier, Date().timeIntervalSince(c.at) < 0.5 { return c.val }
    let ax = AXUIElementCreateApplication(app.processIdentifier); AXUIElementSetMessagingTimeout(ax, 0.1)
    var v = false
    if let w: AXUIElement = axAttr(ax, kAXFocusedWindowAttribute) { v = (axAttr(w, "AXFullScreen") as Bool?) == true }
    ptCache = (app.processIdentifier, Date(), v)
    return v
}
let minSize = CGSize(width: 360, height: 260)
var animate = true
var animDuration = 0.14
var borderWidth: CGFloat = 3
var borderOn = true
let windowRadius = CGFloat(prefs.object(forKey: "windowRadius") as? Double ?? 16)   // raio dos cantos das janelas (medido no Finder sem borda, macOS 27: 16 pt)
var borderGap: CGFloat = -3       // negativo = borda por dentro da janela
var borderAlpha: CGFloat = 0.93
var borderAnimDuration = 0.12
var warpCursor = false            // levar o ponteiro com o foco (Win+setas)
var focusFollowsMouse = false     // a janela por baixo do ponteiro fica ativa
var terminalApp = "Ghostty"
func hexColor(_ s: String) -> CGColor {
    var v: UInt64 = 0; Scanner(string: s.replacingOccurrences(of: "#", with: "")).scanHexInt64(&v)
    return CGColor(red: CGFloat((v >> 16) & 255) / 255, green: CGFloat((v >> 8) & 255) / 255, blue: CGFloat(v & 255) / 255, alpha: 1)
}
var borderHex: [String] = ["33ccff", "00ff99"]
var borderColors: [CGColor] = []
let defaultFloatApps = ["com.microsoft.rdc.macos", "com.apple.ScreenSharing", "com.apple.ActivityMonitor", "org.omarchy.installer",
                        "com.apple.calculator", "com.apple.Passwords"]
// Lê (ou relê) a configuração; usado no arranque e quando se carrega em "Guardar" nas Configurações
func loadConfig() {
    gap = CGFloat(prefs.object(forKey: "gap") as? Double ?? 10)
    floatApps = Set((prefs.array(forKey: "floatApps") as? [String]) ?? defaultFloatApps).subtracting(["pt.bruno.mosaico"])
    animate = prefs.object(forKey: "animate") as? Bool ?? true
    animDuration = prefs.object(forKey: "animDuration") as? Double ?? 0.14
    borderOn = prefs.object(forKey: "border") as? Bool ?? true
    borderWidth = CGFloat(prefs.object(forKey: "borderWidth") as? Double ?? 3)
    borderGap = CGFloat(prefs.object(forKey: "borderGap") as? Double ?? -3)
    borderAlpha = CGFloat(prefs.object(forKey: "borderAlpha") as? Double ?? 0.93)
    borderAnimDuration = prefs.object(forKey: "borderAnimDuration") as? Double ?? 0.12
    warpCursor = prefs.object(forKey: "warpCursor") as? Bool ?? false
    focusFollowsMouse = prefs.bool(forKey: "focusFollowsMouse")
    terminalApp = prefs.string(forKey: "terminal") ?? "Ghostty"
    passThroughApps = Set((prefs.array(forKey: "passThroughApps") as? [String]) ?? defaultPassThrough)
    passThroughOnlyFullscreen = prefs.bool(forKey: "passThroughOnlyFullscreen")
    rdpRawKeys = prefs.object(forKey: "rdpRawKeys") as? Bool ?? true
    borderHex = (prefs.array(forKey: "borderColors") as? [String]) ?? ["33ccff", "00ff99"]
    borderColors = borderHex.map(hexColor).map { $0.copy(alpha: borderAlpha) ?? $0 }
    loadBindings()
}

func log(_ s: String) { NSLog("Mosaico: \(s)") }

// MARK: - Utilitários AX
func axAttr<T>(_ e: AXUIElement, _ a: String) -> T? {
    var v: CFTypeRef?
    guard AXUIElementCopyAttributeValue(e, a as CFString, &v) == .success else { return nil }
    return v as? T
}
func axPoint(_ e: AXUIElement, _ a: String) -> CGPoint? {
    var v: CFTypeRef?
    guard AXUIElementCopyAttributeValue(e, a as CFString, &v) == .success, let val = v else { return nil }
    var p = CGPoint.zero; AXValueGetValue(val as! AXValue, .cgPoint, &p); return p
}
func axSize(_ e: AXUIElement, _ a: String) -> CGSize? {
    var v: CFTypeRef?
    guard AXUIElementCopyAttributeValue(e, a as CFString, &v) == .success, let val = v else { return nil }
    var s = CGSize.zero; AXValueGetValue(val as! AXValue, .cgSize, &s); return s
}
// Coloca a janela no espaço; se ela não aceitar o tamanho todo (largura/altura fixas), fica centrada nele
var refuseCount: [CGWindowID: Int] = [:]
func placeFinal(_ e: AXUIElement, _ r: CGRect, id: CGWindowID = 0) {
    setFrame(e, r)
    guard let s = axSize(e, kAXSizeAttribute) else { return }
    // Janela que recusa o tamanho do mosaico (largura E altura fixas, ex. instaladores): à 2.ª vez passa a flutuar,
    // para não ficar a saltar sempre que o mosaico se reorganiza
    if id != 0 {
        if abs(s.width - r.width) > 12 && abs(s.height - r.height) > 12 {
            refuseCount[id, default: 0] += 1
            if refuseCount[id]! >= 2 && !floating.contains(id) {
                floating.insert(id); log("janela \(id) recusa o tamanho: passa a flutuar")
                scheduleRetile(0.1)
            }
        } else { refuseCount[id] = 0 }
    }
    if s.width < r.width - 2 || s.height < r.height - 2 {
        var p = CGPoint(x: r.minX + max(0, (r.width - s.width) / 2), y: r.minY + max(0, (r.height - s.height) / 2))
        AXUIElementSetAttributeValue(e, kAXPositionAttribute as CFString, AXValueCreate(.cgPoint, &p)!)
    }
}
func setFrame(_ e: AXUIElement, _ r: CGRect) {
    var p = r.origin, s = r.size
    let pv = AXValueCreate(.cgPoint, &p)!, sv = AXValueCreate(.cgSize, &s)!
    AXUIElementSetAttributeValue(e, kAXPositionAttribute as CFString, pv)
    AXUIElementSetAttributeValue(e, kAXSizeAttribute as CFString, sv)
    AXUIElementSetAttributeValue(e, kAXPositionAttribute as CFString, pv)
}

// Coordenadas: AX usa origem no canto superior esquerdo do ecrã principal.
func primaryHeight() -> CGFloat { NSScreen.screens.first?.frame.height ?? 0 }
func axRect(_ r: NSRect) -> CGRect { CGRect(x: r.minX, y: primaryHeight() - r.maxY, width: r.width, height: r.height) }

// MARK: - Modelo
struct Win {
    let id: CGWindowID
    let el: AXUIElement
    let pid: pid_t
    let bundle: String
    var frame: CGRect
}
struct Layout {                       // um por (monitor, Space)
    var order: [CGWindowID] = []
    var ratio: [CGWindowID: CGFloat] = [:]    // fração do 1.º lado em cada divisão
    var flip: Set<CGWindowID> = []            // divisão com orientação trocada
}
var layouts: [String: Layout] = [:]
var floating: Set<CGWindowID> = []
var fullscreen: Set<CGWindowID> = []
var paused = false
var lastApply = Date.distantPast
var lastFocused: CGWindowID = 0
var lastFocusedFrame: CGRect?

func screenKey(_ s: NSScreen) -> (String, CGDirectDisplayID) {
    let did = s.deviceDescription[NSDeviceDescriptionKey("NSScreenNumber")] as! CGDirectDisplayID
    let uuid = CFUUIDCreateString(nil, CGDisplayCreateUUIDFromDisplayID(did).takeRetainedValue())! as String
    let space = CGSManagedDisplayGetCurrentSpace(CGSMainConnectionID(), uuid as CFString)
    return ("\(uuid)#\(space)", did)
}

func onScreenIDs() -> Set<CGWindowID> {
    let list = CGWindowListCopyWindowInfo([.optionOnScreenOnly, .excludeDesktopElements], kCGNullWindowID) as? [[String: Any]] ?? []
    return Set(list.compactMap { ($0[kCGWindowLayer as String] as? Int) == 0 ? $0[kCGWindowNumber as String] as? CGWindowID : nil })
}

// Todas as janelas "normais" visíveis neste momento
func currentWindows() -> [Win] {
    let visible = onScreenIDs()
    var out: [Win] = []
    // apps normais + o próprio Mosaico quando as Configurações estão abertas (entram no mosaico)
    var apps = NSWorkspace.shared.runningApplications.filter { $0.activationPolicy == .regular && !$0.isHidden }
    if settingsWindow?.isVisible == true { apps.append(NSRunningApplication.current) }
    for app in apps {
        let ax = AXUIElementCreateApplication(app.processIdentifier)
        AXUIElementSetMessagingTimeout(ax, 1.0)
        var raw: CFTypeRef?
        let err = AXUIElementCopyAttributeValue(ax, kAXWindowsAttribute as CFString, &raw)
        if err != .success && err != .noValue { log("sem resposta de \(app.localizedName ?? "?") (\(err.rawValue))") }
        guard let wins = raw as? [AXUIElement] else { continue }
        for w in wins {
            var id: CGWindowID = 0
            guard _AXUIElementGetWindow(w, &id) == .success, visible.contains(id) else { continue }
            guard (axAttr(w, kAXSubroleAttribute) as String?) == kAXStandardWindowSubrole else { continue }
            if (axAttr(w, kAXMinimizedAttribute) as Bool?) == true { continue }
            if (axAttr(w, "AXFullScreen") as Bool?) == true { continue }
            guard let p = axPoint(w, kAXPositionAttribute), let s = axSize(w, kAXSizeAttribute) else { continue }
            out.append(Win(id: id, el: w, pid: app.processIdentifier, bundle: app.bundleIdentifier ?? "", frame: CGRect(origin: p, size: s)))
        }
    }
    return out
}

func isTiled(_ w: Win) -> Bool {
    if floating.contains(w.id) || floatApps.contains(w.bundle) { return false }
    var settable: DarwinBoolean = false
    AXUIElementIsAttributeSettable(w.el, kAXSizeAttribute as CFString, &settable)
    if !settable.boolValue { return false }
    return w.frame.width >= minSize.width && w.frame.height >= minSize.height
}

func screenFor(_ r: CGRect) -> NSScreen? {
    let c = CGPoint(x: r.midX, y: r.midY)
    return NSScreen.screens.first { axRect($0.frame).contains(c) } ?? NSScreen.main
}

// MARK: - Dwindle (como o Hyprland)
func dwindle(_ rect: CGRect, _ ids: ArraySlice<CGWindowID>, _ L: Layout, _ out: inout [CGWindowID: CGRect]) {
    guard let first = ids.first else { return }
    if ids.count == 1 { out[first] = rect; return }
    var vertical = rect.width >= rect.height          // divide em esquerda | direita
    if L.flip.contains(first) { vertical.toggle() }
    let r = L.ratio[first] ?? 0.5
    let a: CGRect, b: CGRect
    if vertical {
        let w = (rect.width - gap) * r
        a = CGRect(x: rect.minX, y: rect.minY, width: w, height: rect.height)
        b = CGRect(x: rect.minX + w + gap, y: rect.minY, width: rect.width - w - gap, height: rect.height)
    } else {
        let h = (rect.height - gap) * r
        a = CGRect(x: rect.minX, y: rect.minY, width: rect.width, height: h)
        b = CGRect(x: rect.minX, y: rect.minY + h + gap, width: rect.width, height: rect.height - h - gap)
    }
    out[first] = a
    dwindle(b, ids.dropFirst(), L, &out)
}

// MARK: - Borda com degradê na janela com foco
var borderTarget: CGWindowID = 0
// Raio dos cantos de cada janela (macOS 26+): apps compiladas com o SDK 26 usam 26 pt com barra de
// ferramentas e 16 pt sem ela; apps com SDK antigo mantêm os 10 pt. Afinar por app:
//   defaults write pt.bruno.mosaico windowRadii -dict com.exemplo.app 12
var currentRadius: CGFloat = windowRadius
var sdkCache: [pid_t: Int] = [:]
func sdkMajor(_ app: NSRunningApplication) -> Int {
    if let v = sdkCache[app.processIdentifier] { return v }
    var major = 0
    if let url = app.bundleURL, let info = Bundle(url: url)?.infoDictionary,
       let sdk = info["DTSDKName"] as? String {   // ex.: "macosx26.1"
        major = Int(sdk.drop(while: { !$0.isNumber }).prefix(while: { $0.isNumber })) ?? 0
    }
    sdkCache[app.processIdentifier] = major
    return major
}
func cornerRadius(_ app: NSRunningApplication, _ w: AXUIElement) -> CGFloat {
    if let o = (prefs.dictionary(forKey: "windowRadii") ?? [:])[app.bundleIdentifier ?? ""],
       let v = (o as? Double) ?? Double(o as? String ?? "") { return CGFloat(v) }
    guard sdkMajor(app) >= 26 else { return 10 }
    let kids: [AXUIElement] = axAttr(w, kAXChildrenAttribute) ?? []
    let hasToolbar = kids.contains { (axAttr($0, kAXRoleAttribute) as String?) == kAXToolbarRole }
    return hasToolbar ? windowRadius : windowRadius
}
// A borda é desenhada em camadas Core Animation numa janela transparente por monitor.
// Mudar de janela = animação na placa gráfica, sincronizada com o ecrã (sem mover janelas frame a frame).
var borderNow: CGRect?
var borderTimer: Timer?            // (já não é usado para animar; mantido para compatibilidade)
final class Overlay {
    let win: NSWindow
    let grad = CAGradientLayer(), mask = CALayer()
    let screenFrame: NSRect
    init(_ screen: NSScreen) {
        screenFrame = screen.frame
        win = NSWindow(contentRect: screen.frame, styleMask: .borderless, backing: .buffered, defer: false)
        win.isOpaque = false; win.backgroundColor = .clear; win.hasShadow = false; win.ignoresMouseEvents = true
        // pertence ao desktop atual: ao deslizar para outro desktop, a borda sai a deslizar com ele
        // transient: não aparece no Mission Control (documentado pela Apple); acompanha o desktop ativo
        win.level = .floating; win.collectionBehavior = [.transient, .ignoresCycle, .fullScreenNone]
        win.setFrame(screen.frame, display: false)
        let v = NSView(frame: NSRect(origin: .zero, size: screen.frame.size)); v.wantsLayer = true
        win.contentView = v
        grad.colors = borderColors; grad.startPoint = CGPoint(x: 0, y: 1); grad.endPoint = CGPoint(x: 1, y: 0)
        mask.borderColor = CGColor.black; mask.borderWidth = borderWidth; mask.cornerCurve = .circular
        grad.mask = mask; grad.isHidden = true
        v.layer!.addSublayer(grad)
    }
}
// Uma camada de borda por (monitor, desktop): cada desktop guarda a sua borda, por isso ao voltar
// a um desktop a borda já lá está e entra a deslizar junto com ele.
var overlays: [String: Overlay] = [:]
var overlayDisplay: [String: CGDirectDisplayID] = [:]
var borderScreen: String?
func overlay(for r: CGRect) -> (String, Overlay)? {
    guard let s = screenFor(r) else { return nil }
    let did = s.deviceDescription[NSDeviceDescriptionKey("NSScreenNumber")] as! CGDirectDisplayID
    let key = String(did)   // uma camada por monitor
    if let o = overlays[key], o.screenFrame == s.frame { return (key, o) }
    overlays[key]?.win.orderOut(nil)
    let o = Overlay(s); overlays[key] = o; overlayDisplay[key] = did; o.win.alphaValue = missionControlOpen ? 0 : 1; o.win.orderFrontRegardless()
    return (key, o)
}
func moveBorder(to r: CGRect?, animated: Bool, duration: Double = borderAnimDuration) {
    guard borderOn else { return }
    guard let r = r, !paused else { for o in overlays.values { o.grad.isHidden = true }; borderNow = nil; borderTarget = 0; return }
    if !animated, let n = borderNow, n == r, let d = borderScreen, let cur = overlays[d], !cur.grad.isHidden { return }
    guard let (did, o) = overlay(for: r) else { return }
    if prefs.bool(forKey: "debug") { log("borda → \(Int(r.minX)),\(Int(r.minY)) \(Int(r.width))x\(Int(r.height)) anim=\(animated) alvo=\(borderTarget)") }
    let pad = borderWidth + borderGap
    let ax = r.insetBy(dx: -pad, dy: -pad)
    // AX (topo-esquerda) → coordenadas da camada (base-esquerda do monitor)
    let local = CGRect(x: ax.minX - o.screenFrame.minX, y: (primaryHeight() - ax.maxY) - o.screenFrame.minY, width: ax.width, height: ax.height)
    let sameScreen = borderScreen == did && !o.grad.isHidden
    // esconde a borda nos desktops visíveis dos outros monitores e nos outros desktops deste monitor
    // ficam as bordas dos desktops escondidos de outros monitores? não: só se escondem as do mesmo desktop visível
    if borderScreen != did {
        let myDisplay = overlayDisplay[did]
        for (k, other) in overlays where k != did {
            // nos outros monitores esconde-se sempre; no mesmo monitor (outros desktops) mantém-se para o deslize
            if overlayDisplay[k] != myDisplay { other.grad.isHidden = true }
        }
    }
    borderScreen = did
    o.win.orderFrontRegardless()
    CATransaction.begin()
    if animated && sameScreen && duration > 0 {
        CATransaction.setAnimationDuration(duration)
        CATransaction.setAnimationTimingFunction(CAMediaTimingFunction(controlPoints: 0.2, 0.9, 0.25, 1))
    } else {
        CATransaction.setDisableActions(true)
        o.grad.removeAllAnimations(); o.mask.removeAllAnimations()   // segue já, sem restos de animação
    }
    o.grad.isHidden = false
    o.grad.frame = local
    o.mask.frame = CGRect(origin: .zero, size: local.size)
    o.mask.cornerRadius = currentRadius + borderGap + borderWidth
    CATransaction.commit()
    borderNow = r
}
func showBorder(_ r: CGRect?) { moveBorder(to: r, animated: false) }
// Aplica a configuração nova sem reiniciar (botão Guardar)
func applyConfig() {
    loadConfig()
    for o in overlays.values { o.win.orderOut(nil) }
    overlays.removeAll(); borderNow = nil; borderScreen = nil
    retile(); refreshBorder(force: true); updateStatusIcon()
    log("configuração aplicada")
}
NotificationCenter.default.addObserver(forName: NSApplication.didChangeScreenParametersNotification, object: nil, queue: .main) { _ in
    for o in overlays.values { o.win.orderOut(nil) }; overlays.removeAll()
}

// Durante o arrasto com o rato, a borda segue a janela a 60 fps (posição lida ao WindowServer)
var dragTimer: Timer?
func cgBounds(_ id: CGWindowID) -> CGRect? {
    guard let info = (CGWindowListCopyWindowInfo([.optionIncludingWindow], id) as? [[String: Any]])?.first,
          let b = info[kCGWindowBounds as String] as? [String: CGFloat],
          let r = CGRect(dictionaryRepresentation: b as CFDictionary) else { return nil }
    return r
}
func startDragFollow(predicted: Bool = false) {
    guard dragTimer == nil, borderTarget != 0 else { return }
    borderTimer?.invalidate(); borderTimer = nil
    let t = Timer(timeInterval: 1.0 / 60.0, repeats: true) { _ in
        if NSEvent.pressedMouseButtons & 1 == 0 {
            dragTimer?.invalidate(); dragTimer = nil; dragOffset = nil
            scheduleRetile(0.05); return
        }
        if !predicted, dragOffset == nil, let r = cgBounds(borderTarget), let b = borderNow,
           abs(r.minX - b.minX) > 1 || abs(r.minY - b.minY) > 1 || abs(r.width - b.width) > 1 || abs(r.height - b.height) > 1 {
            borderNow = r; showBorder(r)
        }
    }
    RunLoop.main.add(t, forMode: .common); dragTimer = t
}

var suppressBorderUntil = Date.distantPast
var pendingConfirm: CGWindowID = 0
var keepBorderUntil = Date.distantPast
func refreshBorder(force: Bool = false) {
    guard borderOn else { return }
    if prefs.bool(forKey: "debug") { log("refresh force=\(force) frente=\(NSWorkspace.shared.frontmostApplication?.localizedName ?? "?")") }
    if !force && Date() < suppressBorderUntil { return }
    guard let app = NSWorkspace.shared.frontmostApplication, !isPassThrough() else { showBorder(nil); return }
    // As janelas do próprio Mosaico (Configurações) não levam borda: o sistema não deixa segui-las bem ao arrastar
    if app.processIdentifier == getpid() || settingsWindow?.isKeyWindow == true { moveBorder(to: nil, animated: false); return }
    let axApp = AXUIElementCreateApplication(app.processIdentifier)
    guard let w: AXUIElement = axAttr(axApp, kAXFocusedWindowAttribute),
          (axAttr(w, kAXSubroleAttribute) as String?) == kAXStandardWindowSubrole,
          (axAttr(w, "AXFullScreen") as Bool?) != true,
          let p = axPoint(w, kAXPositionAttribute), let s = axSize(w, kAXSizeAttribute) else {
        if prefs.bool(forKey: "debug") { log("refresh: sem janela com foco em \(app.localizedName ?? "?")") }
        // Logo a seguir a mudar de desktop, o macOS ainda não deu o foco a ninguém (demora ~0,5 s):
        // antecipa e põe a borda na janela da frente desse monitor, que é a que vai ficar com o foco
        if force, let scr = NSScreen.screens.first(where: { NSMouseInRect(NSEvent.mouseLocation, $0.frame, false) }),
           let (_, id, r) = topWindow(on: scr), cache[id] != nil {
            borderTarget = id; moveBorder(to: r, animated: false)
            keepBorderUntil = Date().addingTimeInterval(1.0)   // não a apagar enquanto o macOS não der o foco
            return
        }
        if Date() < keepBorderUntil { return }
        moveBorder(to: nil, animated: false); return }
    var id: CGWindowID = 0; _ = _AXUIElementGetWindow(w, &id)
    // Foco que o macOS dá sozinho a uma janela noutro monitor (ex.: ao deslizar de desktop):
    // espera um instante e confirma, para a borda não "piscar" lá enquanto o foco é corrigido
    if !force && id != borderTarget {
        let wr = CGRect(origin: p, size: s)
        let mouseScreen = NSScreen.screens.first { NSMouseInRect(NSEvent.mouseLocation, $0.frame, false) }
        if let ms = mouseScreen, screenFor(wr) != ms {
            if pendingConfirm != id {
                pendingConfirm = id
                DispatchQueue.main.asyncAfter(deadline: .now() + 0.3) {
                    if pendingConfirm == id { pendingConfirm = 0; if focusedWindowID() == id { refreshBorder(force: true) } }
                }
            }
            return
        }
    }
    pendingConfirm = 0
    let changed = id != borderTarget
    borderTarget = id
    let rad = cornerRadius(app, w)
    currentRadius = rad
    if let a = anims[id] {   // durante a animação da janela, vai para onde ela vai
        let left = max(0.05, animDuration - Date().timeIntervalSince(animStart))
        moveBorder(to: a.to, animated: true, duration: left); return
    }
    moveBorder(to: CGRect(origin: p, size: s), animated: changed)
}

// MARK: - Animação (rápida e suave, como no Hyprland)
struct Anim { let el: AXUIElement; let from: CGRect; let to: CGRect }
var anims: [CGWindowID: Anim] = [:]
var animStart = Date()
var animTimer: Timer?
func easeOut(_ t: Double) -> Double { 1 - pow(1 - t, 3) }
func lerp(_ a: CGRect, _ b: CGRect, _ t: CGFloat) -> CGRect {
    CGRect(x: a.minX + (b.minX - a.minX) * t, y: a.minY + (b.minY - a.minY) * t,
           width: a.width + (b.width - a.width) * t, height: a.height + (b.height - a.height) * t)
}
func animateTo(_ targets: [(CGWindowID, AXUIElement, CGRect, CGRect)]) {
    if !animate || targets.isEmpty { targets.forEach { placeFinal($0.1, $0.3, id: $0.0) }; return }
    let now = Date()
    for (id, el, from, to) in targets {
        // se já estava a animar, parte da posição atual da animação
        var start = from
        if let a = anims[id] {
            let t = CGFloat(easeOut(min(1, now.timeIntervalSince(animStart) / animDuration)))
            start = lerp(a.from, a.to, t)
        }
        anims[id] = Anim(el: el, from: start, to: to)
    }
    animStart = now
    if let mine = anims[borderTarget] {   // a borda faz a mesma viagem, animada pela placa gráfica
        moveBorder(to: mine.to, animated: true, duration: animDuration)
    }
    if animTimer == nil {
        let t = Timer(timeInterval: 1.0 / 60.0, repeats: true) { _ in animStep() }
        RunLoop.main.add(t, forMode: .common); animTimer = t
    }
}
func animStep() {
    let raw = min(1, Date().timeIntervalSince(animStart) / animDuration)
    let t = CGFloat(easeOut(raw))
    lastApply = Date()
    for (id, a) in anims {
        let r = raw >= 1 ? a.to : lerp(a.from, a.to, t)
        if raw >= 1 { placeFinal(a.el, r, id: id) } else { setFrame(a.el, r) }

    }
    if raw >= 1 {
        anims.removeAll(); animTimer?.invalidate(); animTimer = nil
        // no fim, a borda volta a ler a janela com foco (pode ter mudado durante a animação, ex. Win+Shift+setas)
        DispatchQueue.main.async { refreshBorder() }
        DispatchQueue.main.asyncAfter(deadline: .now() + 0.12) { refreshBorder() }
    }
}

// MARK: - Aplicar mosaico
var cache: [CGWindowID: Win] = [:]

func retile() {
    if paused { return }
    let wins = currentWindows()
    cache = Dictionary(uniqueKeysWithValues: wins.map { ($0.id, $0) })
    let focusedID = focusedWindowID()
    var byScreen: [String: (NSScreen, [Win])] = [:]
    for w in wins where isTiled(w) {
        guard let s = screenFor(w.frame) else { continue }
        let (k, _) = screenKey(s)
        byScreen[k, default: (s, [])].1.append(w)
    }
    lastApply = Date()
    for (k, (screen, ws)) in byScreen {
        var L = layouts[k] ?? Layout()
        let present = Set(ws.map { $0.id })
        L.order.removeAll { !present.contains($0) }
        for w in ws where !L.order.contains(w.id) {
            // nova janela entra a seguir à que tem o foco (como no Hyprland)
            if let i = L.order.firstIndex(of: lastFocused) { L.order.insert(w.id, at: i + 1) } else { L.order.append(w.id) }
        }
        layouts[k] = L
        let vf = axRect(screen.visibleFrame).insetBy(dx: gap, dy: gap)
        var frames: [CGWindowID: CGRect] = [:]
        dwindle(vf, L.order[...], L, &frames)
        var moves: [(CGWindowID, AXUIElement, CGRect, CGRect)] = []
        for w in ws {
            let target = fullscreen.contains(w.id) ? axRect(screen.visibleFrame) : (frames[w.id] ?? w.frame)
            if abs(target.minX - w.frame.minX) > 1 || abs(target.minY - w.frame.minY) > 1 ||
               abs(target.width - w.frame.width) > 1 || abs(target.height - w.frame.height) > 1 {
                moves.append((w.id, w.el, w.frame, target))
            }
        }
        animateTo(moves)
        if let f = focusedID, fullscreen.contains(f), let fw = cache[f] { AXUIElementPerformAction(fw.el, kAXRaiseAction as CFString) }
    }
    lastApply = Date()
    refocusIfLost(wins)
    refreshBorder()
}

// Quando a janela com foco fecha, o foco passa para a janela mais próxima no mesmo ecrã (como no Hyprland)
func refocusIfLost(_ wins: [Win]) {
    if let id = focusedWindowID(), cache[id] != nil {
        lastFocused = id; lastFocusedFrame = cache[id]!.frame; return
    }
    guard let old = lastFocusedFrame, cache[lastFocused] == nil else { return }
    // Só intervém se a app da frente ficou mesmo sem janela com foco (ex.: fechou-se a última).
    // Diálogos que fecham (ex.: "A guardar…" do DaVinci) não fazem saltar o foco.
    if let front = NSWorkspace.shared.frontmostApplication {
        let axApp = AXUIElementCreateApplication(front.processIdentifier)
        if (axAttr(axApp, kAXFocusedWindowAttribute) as AXUIElement?) != nil { return }
    }
    let c = CGPoint(x: old.midX, y: old.midY)
    let oldScreen = screenFor(old)
    let candidates = wins.filter { screenFor($0.frame) == oldScreen }   // nunca salta para outro monitor
    let pick = candidates.min { a, b in
        hypot(a.frame.midX - c.x, a.frame.midY - c.y) < hypot(b.frame.midX - c.x, b.frame.midY - c.y)
    }
    if let w = pick { focus(w); lastFocusedFrame = w.frame }
}

var pending: DispatchWorkItem?
func scheduleRetile(_ delay: Double = 0.05) {
    pending?.cancel()
    let w = DispatchWorkItem { retile() }
    pending = w
    DispatchQueue.main.asyncAfter(deadline: .now() + delay, execute: w)
}

// MARK: - Foco
func focusedWindowID() -> CGWindowID? {
    guard let app = NSWorkspace.shared.frontmostApplication else { return nil }
    let ax = AXUIElementCreateApplication(app.processIdentifier)
    guard let w: AXUIElement = axAttr(ax, kAXFocusedWindowAttribute) else { return nil }
    var id: CGWindowID = 0
    return _AXUIElementGetWindow(w, &id) == .success ? id : nil
}

func focus(_ w: Win) {
    // O macOS 14+ ignora pedidos de "activate" vindos de apps em segundo plano; pela Acessibilidade funciona
    let axApp = AXUIElementCreateApplication(w.pid)
    AXUIElementSetAttributeValue(axApp, kAXFrontmostAttribute as CFString, kCFBooleanTrue)
    AXUIElementSetAttributeValue(w.el, kAXMainAttribute as CFString, kCFBooleanTrue)
    AXUIElementSetAttributeValue(w.el, kAXFocusedAttribute as CFString, kCFBooleanTrue)
    AXUIElementPerformAction(w.el, kAXRaiseAction as CFString)
    NSRunningApplication(processIdentifier: w.pid)?.activate(options: [])
    lastFocused = w.id; lastFocusedFrame = w.frame
    if let sc = screenFor(w.frame) { lastOnScreen[did(sc)] = w.id }
    DispatchQueue.main.asyncAfter(deadline: .now() + 0.05) { refreshBorder() }
}

enum Dir { case left, right, up, down }

func neighbor(of cur: Win, _ d: Dir, in wins: [Win]) -> Win? {
    let c = CGPoint(x: cur.frame.midX, y: cur.frame.midY)
    var best: (Win, CGFloat)?
    for w in wins where w.id != cur.id {
        let p = CGPoint(x: w.frame.midX, y: w.frame.midY)
        let dx = p.x - c.x, dy = p.y - c.y
        let ok: Bool
        switch d {
        case .left: ok = dx < -10 && abs(dy) < abs(dx) * 2
        case .right: ok = dx > 10 && abs(dy) < abs(dx) * 2
        case .up: ok = dy < -10 && abs(dx) < abs(dy) * 2
        case .down: ok = dy > 10 && abs(dx) < abs(dy) * 2
        }
        if !ok { continue }
        let primary = (d == .left || d == .right) ? abs(dx) : abs(dy)
        let secondary = (d == .left || d == .right) ? abs(dy) : abs(dx)
        let score = primary + secondary * 2
        if best == nil || score < best!.1 { best = (w, score) }
    }
    return best?.0
}

func current() -> (Win, [Win])? {
    let wins = currentWindows()
    cache = Dictionary(uniqueKeysWithValues: wins.map { ($0.id, $0) })
    guard let id = focusedWindowID(), let w = cache[id] else { return nil }
    return (w, wins)
}

func layoutKey(for w: Win) -> String? { screenFor(w.frame).map { screenKey($0).0 } }

// MARK: - Ações
// Versão rápida para o foco: usa as janelas já conhecidas e as posições do WindowServer (1 só pedido),
// em vez de perguntar a todas as apps (era isso que demorava ~0,5 s).
var unknownChecked: Set<CGWindowID> = []   // janelas que não são "normais" (já verificadas) não forçam nova lista
func fastCurrent() -> (Win, [Win])? {
    let list = CGWindowListCopyWindowInfo([.optionOnScreenOnly, .excludeDesktopElements], kCGNullWindowID) as? [[String: Any]] ?? []
    var wins: [Win] = []
    let regular = Set(NSWorkspace.shared.runningApplications.filter { $0.activationPolicy == .regular }.map { $0.processIdentifier })
    for i in list where (i[kCGWindowLayer as String] as? Int) == 0 {
        guard let id = i[kCGWindowNumber as String] as? CGWindowID else { continue }
        // janela nova/desconhecida de uma app normal (e com tamanho de janela) → refazer a lista completa
        if cache[id] == nil, let pid = i[kCGWindowOwnerPID as String] as? pid_t, regular.contains(pid),
           let b = i[kCGWindowBounds as String] as? [String: CGFloat], (b["Width"] ?? 0) >= minSize.width, (b["Height"] ?? 0) >= minSize.height,
           !unknownChecked.contains(id) {
            unknownChecked.insert(id)
            return current()
        }
        guard var w = cache[id],
              let b = i[kCGWindowBounds as String] as? [String: CGFloat],
              let r = CGRect(dictionaryRepresentation: b as CFDictionary) else { continue }
        w.frame = r; wins.append(w)
    }
    let fid = focusedWindowID() ?? lastFocused
    guard let w = wins.first(where: { $0.id == fid }) else { return current() }
    return (w, wins)
}

func actFocus(_ d: Dir) {
    guard let (w, wins) = fastCurrent() else { return }
    if let n = neighbor(of: w, d, in: wins) {
        borderTarget = n.id
        moveBorder(to: n.frame, animated: true)     // a borda parte logo, sem esperar pela app
        focus(n)
        if warpCursor || focusFollowsMouse { CGWarpMouseCursorPosition(CGPoint(x: n.frame.midX, y: n.frame.midY)) }   // com foco-segue-o-rato o ponteiro tem de ir junto
    }
}

// Win+Alt+←/→: passa o foco para o monitor ao lado (a última janela usada lá, ou a maior) e leva o rato
var lastOnScreen: [CGDirectDisplayID: CGWindowID] = [:]
func did(_ s: NSScreen) -> CGDirectDisplayID { s.deviceDescription[NSDeviceDescriptionKey("NSScreenNumber")] as! CGDirectDisplayID }
// dar foco a uma janela que o Mosaico não gere (pela Acessibilidade)
func focusRaw(_ pid: pid_t, _ id: CGWindowID) {
    let axApp = AXUIElementCreateApplication(pid)
    AXUIElementSetAttributeValue(axApp, kAXFrontmostAttribute as CFString, kCFBooleanTrue)
    if let ws: [AXUIElement] = axAttr(axApp, kAXWindowsAttribute) {
        for w in ws { var wid: CGWindowID = 0
            if _AXUIElementGetWindow(w, &wid) == .success, wid == id {
                AXUIElementSetAttributeValue(w, kAXMainAttribute as CFString, kCFBooleanTrue)
                AXUIElementSetAttributeValue(w, kAXFocusedAttribute as CFString, kCFBooleanTrue) } }
    }
}
// janela visível mais à frente num monitor (de qualquer app normal), segundo o WindowServer
func topWindow(on screen: NSScreen) -> (pid_t, CGWindowID, CGRect)? {
    let regular = Set(NSWorkspace.shared.runningApplications.filter { $0.activationPolicy == .regular }.map { $0.processIdentifier })
    let list = CGWindowListCopyWindowInfo([.optionOnScreenOnly, .excludeDesktopElements], kCGNullWindowID) as? [[String: Any]] ?? []
    for i in list where (i[kCGWindowLayer as String] as? Int) == 0 {
        guard let pid = i[kCGWindowOwnerPID as String] as? pid_t, regular.contains(pid), pid != getpid(),
              let id = i[kCGWindowNumber as String] as? CGWindowID,
              let b = i[kCGWindowBounds as String] as? [String: CGFloat],
              let r = CGRect(dictionaryRepresentation: b as CFDictionary), r.width >= minSize.width, r.height >= minSize.height,
              screenFor(r) == screen else { continue }
        return (pid, id, r)
    }
    return nil
}

func actFocusMonitor(_ d: Dir) {
    let wins = fastCurrent()?.1 ?? currentWindows()
    let screens = NSScreen.screens.sorted { $0.frame.minX < $1.frame.minX }
    let curScreen: NSScreen? = {
        if let id = focusedWindowID(), let w = cache[id] { return screenFor(w.frame) }
        return NSScreen.screens.first { NSMouseInRect(NSEvent.mouseLocation, $0.frame, false) }
    }()
    guard let cur = curScreen, let i = screens.firstIndex(of: cur) else { return }
    let j = d == .left ? i - 1 : i + 1
    guard j >= 0 && j < screens.count else { return }
    let target = screens[j]
    let there = wins.filter { screenFor($0.frame) == target }
    let pick = there.first { $0.id == lastOnScreen[did(target)] } ?? there.max { $0.frame.width * $0.frame.height < $1.frame.width * $1.frame.height }
    let center: CGPoint
    if let w = pick { borderTarget = w.id; moveBorder(to: w.frame, animated: true); focus(w); center = CGPoint(x: w.frame.midX, y: w.frame.midY) }
    else if let (pid, id, r) = topWindow(on: target) {
        // ex.: RDP em ecrã inteiro nativo nesse monitor → dá-lhe o foco a ele
        let axApp = AXUIElementCreateApplication(pid)
        AXUIElementSetAttributeValue(axApp, kAXFrontmostAttribute as CFString, kCFBooleanTrue)
        if let ws: [AXUIElement] = axAttr(axApp, kAXWindowsAttribute) {
            for w in ws { var wid: CGWindowID = 0; if _AXUIElementGetWindow(w, &wid) == .success, wid == id {
                AXUIElementSetAttributeValue(w, kAXMainAttribute as CFString, kCFBooleanTrue)
                AXUIElementPerformAction(w, kAXRaiseAction as CFString) } }
        }
        moveBorder(to: nil, animated: false)
        center = CGPoint(x: r.midX, y: r.midY)
    } else { let r = axRect(target.frame); center = CGPoint(x: r.midX, y: r.midY) }
    CGWarpMouseCursorPosition(center)
}

// Mover a janela ativa para outro desktop do macOS (sem desligar proteções do sistema):
// "agarra" a janela pela barra de cima e carrega no atalho nativo de mudar de desktop, como se
// fosse o utilizador a arrastá-la; o macOS leva-a para o desktop novo e larga-a lá.
let digitKeys: [CGKeyCode] = [18, 19, 20, 21, 23, 22, 26, 28, 25]
func postKey(_ k: CGKeyCode, _ flags: CGEventFlags) {
    for down in [true, false] {
        let e = CGEvent(keyboardEventSource: nil, virtualKey: k, keyDown: down); e?.flags = flags; e?.post(tap: .cghidEventTap)
    }
}
func postMouse(_ t: CGEventType, _ p: CGPoint) {
    CGEvent(mouseEventSource: nil, mouseType: t, mouseCursorPosition: p, mouseButton: .left)?.post(tap: .cghidEventTap)
}
func actMoveToDesk(_ d: Dir? = nil, number: Int? = nil) {
    guard let (w, _) = fastCurrent() ?? current() else { return }
    let f = w.frame
    let grab = CGPoint(x: f.minX + min(110, f.width / 3), y: f.minY + 8)   // barra de cima, longe dos botões
    let back = mouseAX()
    focus(w)
    moveBorder(to: nil, animated: false)
    postMouse(.mouseMoved, grab)
    DispatchQueue.main.asyncAfter(deadline: .now() + 0.05) {
        postMouse(.leftMouseDown, grab)
        postMouse(.leftMouseDragged, CGPoint(x: grab.x + 2, y: grab.y))
        DispatchQueue.main.asyncAfter(deadline: .now() + 0.08) {
            if let n = number { postKey(digitKeys[n - 1], .maskControl) }                       // Win+N nativo
            else { postKey(d == .left ? 123 : 124, [.maskCommand, .maskAlternate, .maskNumericPad, .maskSecondaryFn]) }  // Ctrl+Alt+seta
            DispatchQueue.main.asyncAfter(deadline: .now() + 0.55) {
                postMouse(.leftMouseUp, CGPoint(x: grab.x + 2, y: grab.y))
                DispatchQueue.main.asyncAfter(deadline: .now() + 0.05) {
                    CGWarpMouseCursorPosition(back)
                    scheduleRetile(0.1)
                    DispatchQueue.main.asyncAfter(deadline: .now() + 0.25) { refreshBorder(force: true) }
                }
            }
        }
    }
}

func actSwap(_ d: Dir) {
    if prefs.bool(forKey: "debug") { log("swap \(d)") }
    guard let (w, wins) = current() else { return }
    guard let n = neighbor(of: w, d, in: wins.filter(isTiled)), let k1 = layoutKey(for: w), let k2 = layoutKey(for: n) else { return }
    if k1 == k2, var L = layouts[k1], let i = L.order.firstIndex(of: w.id), let j = L.order.firstIndex(of: n.id) {
        L.order.swapAt(i, j); layouts[k1] = L
    } else if var A = layouts[k1], var B = layouts[k2], let i = A.order.firstIndex(of: w.id), let j = B.order.firstIndex(of: n.id) {
        // entre monitores: troca de lugar e move a janela para o outro ecrã
        A.order[i] = n.id; B.order[j] = w.id; layouts[k1] = A; layouts[k2] = B
        let wf = w.frame, nf = n.frame
        setFrame(w.el, nf); setFrame(n.el, wf)
    }
    retile(); focus(w)
}

func sendCmd(_ key: CGKeyCode, to pid: pid_t) {
    for down in [true, false] {
        let e = CGEvent(keyboardEventSource: nil, virtualKey: key, keyDown: down)
        e?.flags = .maskCommand
        e?.postToPid(pid)
    }
}
// Win+W: fecha a janela (botão fechar; se a app não o expuser, envia Cmd+W)
func actClose() {
    guard let (w, _) = fastCurrent() ?? current() else {
        if let app = NSWorkspace.shared.frontmostApplication { sendCmd(13, to: app.processIdentifier) }
        return
    }
    lastFocused = w.id; lastFocusedFrame = w.frame
    hideBorderIfTargetGone()
    if let b: AXUIElement = axAttr(w.el, kAXCloseButtonAttribute), AXUIElementPerformAction(b, kAXPressAction as CFString) == .success {
    } else { sendCmd(13, to: w.pid) }
    scheduleRetile(0.15)
}
// Win+M: minimiza a janela ativa; as outras ocupam o espaço e o foco passa para a mais próxima
func actMinimize() {
    guard let (w, wins) = fastCurrent() ?? current() else { return }
    lastFocused = w.id; lastFocusedFrame = w.frame
    moveBorder(to: nil, animated: false)
    AXUIElementSetAttributeValue(w.el, kAXMinimizedAttribute as CFString, kCFBooleanTrue)
    // foco para a janela mais próxima no mesmo monitor
    let sc = screenFor(w.frame)
    if let n = wins.filter({ $0.id != w.id && screenFor($0.frame) == sc })
        .min(by: { hypot($0.frame.midX - w.frame.midX, $0.frame.midY - w.frame.midY) < hypot($1.frame.midX - w.frame.midX, $1.frame.midY - w.frame.midY) }) {
        DispatchQueue.main.asyncAfter(deadline: .now() + 0.25) { focus(n) }
    }
    scheduleRetile(0.15)
}
// Win+Q: termina a app (como Cmd+Q: a app pode pedir para guardar). Não fecha o Finder.
func actQuit() {
    guard let app = NSWorkspace.shared.frontmostApplication, app.bundleIdentifier != "com.apple.finder" else { actClose(); return }
    if let id = focusedWindowID(), let w = cache[id] { lastFocused = w.id; lastFocusedFrame = w.frame }
    app.terminate()
    hideBorderIfTargetGone()
    // Apps que só se escondem quando lhes pedem para sair (ex.: Teams, WhatsApp): se ao fim de 2 s
    // ainda correm e já não têm janelas (portanto não estão a pedir para guardar nada), são terminadas à força
    DispatchQueue.main.asyncAfter(deadline: .now() + 2.0) {
        guard !app.isTerminated else { return }
        let ax = AXUIElementCreateApplication(app.processIdentifier)
        let wins: [AXUIElement] = axAttr(ax, kAXWindowsAttribute) ?? []
        let visible = wins.filter { (axAttr($0, kAXMinimizedAttribute) as Bool?) != true }
        if visible.isEmpty { app.forceTerminate(); log("forçado a terminar: \(app.localizedName ?? "?")") }
    }
    scheduleRetile(0.3)
}

func actFloat() {
    guard let (w, _) = current() else { return }
    if floating.contains(w.id) { floating.remove(w.id) } else {
        floating.insert(w.id)
        if let s = screenFor(w.frame) {   // flutuante: centrada, 60% do ecrã
            let v = axRect(s.visibleFrame)
            setFrame(w.el, CGRect(x: v.midX - v.width * 0.3, y: v.midY - v.height * 0.3, width: v.width * 0.6, height: v.height * 0.6))
        }
    }
    retile()
}

func actFullscreen() {
    guard let (w, _) = current() else { return }
    if fullscreen.contains(w.id) { fullscreen.remove(w.id) } else { fullscreen.insert(w.id) }
    retile(); AXUIElementPerformAction(w.el, kAXRaiseAction as CFString)
}

func actFlip() {
    guard let (w, _) = current(), let k = layoutKey(for: w), var L = layouts[k], let i = L.order.firstIndex(of: w.id) else { return }
    let node = L.order[max(0, i == L.order.count - 1 ? i - 1 : i)]
    if L.flip.contains(node) { L.flip.remove(node) } else { L.flip.insert(node) }
    layouts[k] = L; retile()
}

func actResize(_ delta: CGFloat) {
    guard let (w, _) = current(), let k = layoutKey(for: w), var L = layouts[k], let i = L.order.firstIndex(of: w.id), L.order.count > 1 else { return }
    // a janela é o 1.º lado da sua divisão, exceto a última (que é o 2.º lado da anterior)
    if i == L.order.count - 1 {
        let node = L.order[i - 1]; L.ratio[node] = min(0.85, max(0.15, (L.ratio[node] ?? 0.5) - delta))
    } else {
        let node = L.order[i]; L.ratio[node] = min(0.85, max(0.15, (L.ratio[node] ?? 0.5) + delta))
    }
    layouts[k] = L; retile()
}

func launch(_ app: String) {
    let p = Process(); p.executableURL = URL(fileURLWithPath: "/usr/bin/open"); p.arguments = ["-na", app]
    try? p.run()
}

func actPause() {
    paused.toggle()
    DispatchQueue.main.async { rebuildMenu() }
    log(paused ? "pausado" : "retomado")
    if !paused { retile() } else { showBorder(nil) }
}

// MARK: - Teclado
// MARK: - Teclado em bruto para o Remote Desktop
let rdpBundle = "com.microsoft.rdc.macos"
var rdpFront = false
var rdpRawKeys = true
func swapCtrlCmd(_ e: CGEvent) {
    var raw = e.flags.rawValue
    let cmd = raw & CGEventFlags.maskCommand.rawValue != 0, ctl = raw & CGEventFlags.maskControl.rawValue != 0
    raw &= ~(CGEventFlags.maskCommand.rawValue | CGEventFlags.maskControl.rawValue)
    if cmd { raw |= CGEventFlags.maskControl.rawValue }
    if ctl { raw |= CGEventFlags.maskCommand.rawValue }
    // bits de lado esquerdo/direito: 0x1 Ctrl esq ↔ 0x8 Cmd esq, 0x2000 Ctrl dir ↔ 0x10 Cmd dir
    let lc: UInt64 = 0x1, lm: UInt64 = 0x8, rc: UInt64 = 0x2000, rm: UInt64 = 0x10
    let had = (lc: raw & lc != 0, lm: raw & lm != 0, rc: raw & rc != 0, rm: raw & rm != 0)
    raw &= ~(lc | lm | rc | rm)
    if had.lc { raw |= lm }; if had.lm { raw |= lc }; if had.rc { raw |= rm }; if had.rm { raw |= rc }
    e.flags = CGEventFlags(rawValue: raw)
    if e.type == .flagsChanged {
        let k = e.getIntegerValueField(.keyboardEventKeycode)
        let map: [Int64: Int64] = [55: 59, 59: 55, 54: 62, 62: 54]
        if let n = map[k] { e.setIntegerValueField(.keyboardEventKeycode, value: n) }
    }
}
// Atalhos do macOS que o sistema apanha antes de qualquer app: desligados enquanto o RDP está à frente
// (Mission Control Alt+↑, Spotlight Ctrl+Espaço, desktops Ctrl+Alt+setas e Win+1…9)
let rdpBlockedHotkeys = [32, 64, 79, 81, 118, 119, 120, 121, 122, 123, 124, 125, 126]
// Estado dos atalhos do macOS: sempre recalculado a partir da app que está à frente (sem filas nem corridas)
var hotkeysWritten: Bool? = nil
var forceHotkeysOn = false     // durante a saída do RDP por teclado
func setSystemHotkeys(enabled: Bool, then done: (() -> Void)? = nil) {
    if hotkeysWritten == enabled { done?(); return }
    writeHotkeys(enabled: enabled)
    hotkeysWritten = enabled
    log("atalhos do macOS \(enabled ? "ligados" : "desligados (RDP à frente)")")
    DispatchQueue.global(qos: .userInteractive).async {
        let a = Process(); a.executableURL = URL(fileURLWithPath: "/System/Library/PrivateFrameworks/SystemAdministration.framework/Resources/activateSettings")
        a.arguments = ["-u"]; try? a.run(); a.waitUntilExit()
        if let d = done { DispatchQueue.main.asyncAfter(deadline: .now() + 0.1, execute: d) }
    }
}
// Escreve pelas preferências do sistema (cfprefsd), sem mexer no ficheiro por baixo dele
func writeHotkeys(enabled: Bool) {
    let app = "com.apple.symbolichotkeys" as CFString
    guard var all = CFPreferencesCopyValue("AppleSymbolicHotKeys" as CFString, app, kCFPreferencesCurrentUser, kCFPreferencesAnyHost) as? [String: Any] else { return }
    for k in rdpBlockedHotkeys {
        if var e = all[String(k)] as? [String: Any] { e["enabled"] = enabled; all[String(k)] = e }
    }
    CFPreferencesSetValue("AppleSymbolicHotKeys" as CFString, all as CFDictionary, app, kCFPreferencesCurrentUser, kCFPreferencesAnyHost)
    CFPreferencesSynchronize(app, kCFPreferencesCurrentUser, kCFPreferencesAnyHost)
}
func escapeRDP(left: Bool) {
    log("saída do RDP para o desktop \(left ? "anterior" : "seguinte")")
    for down in [true, false] {   // atalho nativo de mudar de desktop, marcado para não ser trocado
        let e = CGEvent(keyboardEventSource: nil, virtualKey: left ? 123 : 124, keyDown: down)
        e?.flags = [.maskCommand, .maskAlternate, .maskNumericPad, .maskSecondaryFn]
        e?.setIntegerValueField(.eventSourceUserData, value: 0x4D4F5341)
        e?.post(tap: .cghidEventTap)
    }
}
func updateRDPState() {
    rdpFront = NSWorkspace.shared.frontmostApplication?.bundleIdentifier == rdpBundle
    // os atalhos do macOS ficam sempre ligados (a troca no tap de hardware evita que apanhem as teclas do RDP)
    setSystemHotkeys(enabled: true)
}


// MARK: - Atalhos configuráveis
// Modificadores pelo nome das teclas físicas do Ducky: Win = Control do Mac, Ctrl = Command do Mac
let MWIN: UInt8 = 1, MCTRL: UInt8 = 2, MALT: UInt8 = 4, MSHIFT: UInt8 = 8
struct Combo: Hashable { var mods: UInt8; var key: UInt16 }
func modsOf(_ f: CGEventFlags) -> UInt8 {
    var m: UInt8 = 0
    if f.contains(.maskControl) { m |= MWIN }; if f.contains(.maskCommand) { m |= MCTRL }
    if f.contains(.maskAlternate) { m |= MALT }; if f.contains(.maskShift) { m |= MSHIFT }
    return m
}
struct Bind { let id: String; let label: String; let group: String; let def: Combo? }
let kLeft: UInt16 = 123, kRight: UInt16 = 124, kDown: UInt16 = 125, kUp: UInt16 = 126
let binds: [Bind] = [
    Bind(id: "focar_esquerda", label: "Foco para a esquerda", group: "Janelas", def: Combo(mods: MWIN, key: 123)),
    Bind(id: "focar_direita", label: "Foco para a direita", group: "Janelas", def: Combo(mods: MWIN, key: 124)),
    Bind(id: "focar_cima", label: "Foco para cima", group: "Janelas", def: Combo(mods: MWIN, key: 126)),
    Bind(id: "focar_baixo", label: "Foco para baixo", group: "Janelas", def: Combo(mods: MWIN, key: 125)),
    Bind(id: "trocar_esquerda", label: "Trocar com a janela à esquerda", group: "Janelas", def: Combo(mods: MWIN | MCTRL, key: 123)),
    Bind(id: "trocar_direita", label: "Trocar com a janela à direita", group: "Janelas", def: Combo(mods: MWIN | MCTRL, key: 124)),
    Bind(id: "trocar_cima", label: "Trocar com a janela de cima", group: "Janelas", def: Combo(mods: MWIN | MCTRL, key: 126)),
    Bind(id: "trocar_baixo", label: "Trocar com a janela de baixo", group: "Janelas", def: Combo(mods: MWIN | MCTRL, key: 125)),
    Bind(id: "monitor_esquerda", label: "Foco no monitor da esquerda", group: "Janelas", def: Combo(mods: MWIN | MALT, key: 123)),
    Bind(id: "monitor_direita", label: "Foco no monitor da direita", group: "Janelas", def: Combo(mods: MWIN | MALT, key: 124)),
    Bind(id: "fechar", label: "Fechar janela", group: "Janelas", def: Combo(mods: MWIN, key: 13)),
    Bind(id: "terminar_app", label: "Terminar aplicação", group: "Janelas", def: Combo(mods: MWIN, key: 12)),
    Bind(id: "minimizar", label: "Minimizar janela", group: "Janelas", def: Combo(mods: MALT, key: 125)),
    Bind(id: "flutuar", label: "Flutuar / voltar ao mosaico", group: "Janelas", def: Combo(mods: MWIN, key: 17)),
    Bind(id: "ecra_inteiro", label: "Ecrã inteiro", group: "Janelas", def: Combo(mods: MWIN, key: 3)),
    Bind(id: "trocar_divisao", label: "Trocar divisão (lado a lado / empilhado)", group: "Janelas", def: Combo(mods: MWIN, key: 38)),
    Bind(id: "encolher", label: "Encolher", group: "Janelas", def: Combo(mods: MWIN, key: 44)),
    Bind(id: "aumentar", label: "Aumentar", group: "Janelas", def: Combo(mods: MWIN, key: 33)),
    Bind(id: "mover_ambiente_anterior", label: "Mover janela para o desktop anterior", group: "Desktops", def: Combo(mods: MCTRL | MALT | MSHIFT, key: 123)),
    Bind(id: "mover_ambiente_seguinte", label: "Mover janela para o desktop seguinte", group: "Desktops", def: Combo(mods: MCTRL | MALT | MSHIFT, key: 124)),
    Bind(id: "mover_ambiente_1", label: "Mover janela para o desktop 1", group: "Desktops", def: Combo(mods: MCTRL | MALT | MSHIFT, key: 18)),
    Bind(id: "mover_ambiente_2", label: "Mover janela para o desktop 2", group: "Desktops", def: Combo(mods: MCTRL | MALT | MSHIFT, key: 19)),
    Bind(id: "mover_ambiente_3", label: "Mover janela para o desktop 3", group: "Desktops", def: Combo(mods: MCTRL | MALT | MSHIFT, key: 20)),
    Bind(id: "mover_ambiente_4", label: "Mover janela para o desktop 4", group: "Desktops", def: Combo(mods: MCTRL | MALT | MSHIFT, key: 21)),
    Bind(id: "mover_ambiente_5", label: "Mover janela para o desktop 5", group: "Desktops", def: Combo(mods: MCTRL | MALT | MSHIFT, key: 23)),
    Bind(id: "mover_ambiente_6", label: "Mover janela para o desktop 6", group: "Desktops", def: Combo(mods: MCTRL | MALT | MSHIFT, key: 22)),
    Bind(id: "mover_ambiente_7", label: "Mover janela para o desktop 7", group: "Desktops", def: Combo(mods: MCTRL | MALT | MSHIFT, key: 26)),
    Bind(id: "mover_ambiente_8", label: "Mover janela para o desktop 8", group: "Desktops", def: Combo(mods: MCTRL | MALT | MSHIFT, key: 28)),
    Bind(id: "mover_ambiente_9", label: "Mover janela para o desktop 9", group: "Desktops", def: Combo(mods: MCTRL | MALT | MSHIFT, key: 25)),
    Bind(id: "terminal", label: "Abrir terminal", group: "Mosaico e aplicações", def: Combo(mods: MWIN, key: 36)),
    Bind(id: "browser", label: "Abrir browser (Edge)", group: "Mosaico e aplicações", def: Combo(mods: MWIN | MSHIFT, key: 11)),
    Bind(id: "ficheiros", label: "Abrir Finder", group: "Mosaico e aplicações", def: Combo(mods: MWIN | MSHIFT, key: 3)),
    Bind(id: "pausa", label: "Pausar / retomar o Mosaico", group: "Mosaico e aplicações", def: Combo(mods: MWIN | MSHIFT, key: 49)),
    Bind(id: "configuracoes", label: "Abrir Configurações", group: "Mosaico e aplicações", def: Combo(mods: MWIN, key: 43)),
]
var bindingOf: [String: Combo] = [:]
var comboToAction: [Combo: String] = [:]
var recordingShortcut = false
func comboString(_ c: Combo) -> String { "\(c.mods):\(c.key)" }
func parseCombo(_ s: String) -> Combo? {
    let p = s.split(separator: ":"); guard p.count == 2, let m = UInt8(p[0]), let k = UInt16(p[1]) else { return nil }
    return Combo(mods: m, key: k)
}
func loadBindings() {
    let saved = prefs.dictionary(forKey: "atalhos") as? [String: String] ?? [:]
    bindingOf = [:]; comboToAction = [:]
    for b in binds {
        let c: Combo? = saved[b.id].map { $0.isEmpty ? nil : parseCombo($0) } ?? b.def
        if let c = c { bindingOf[b.id] = c; comboToAction[c] = b.id }
    }
}
let actions: [String: () -> Void] = [
    "focar_esquerda": { actFocus(.left) }, "focar_direita": { actFocus(.right) },
    "focar_cima": { actFocus(.up) }, "focar_baixo": { actFocus(.down) },
    "trocar_esquerda": { actSwap(.left) }, "trocar_direita": { actSwap(.right) },
    "trocar_cima": { actSwap(.up) }, "trocar_baixo": { actSwap(.down) },
    "monitor_esquerda": { actFocusMonitor(.left) }, "monitor_direita": { actFocusMonitor(.right) },
    "fechar": { actClose() }, "terminar_app": { actQuit() }, "flutuar": { actFloat() }, "minimizar": { actMinimize() },
    "ecra_inteiro": { actFullscreen() }, "trocar_divisao": { actFlip() },
    "encolher": { actResize(-0.05) }, "aumentar": { actResize(0.05) },
    "terminal": { launch(terminalApp) }, "browser": { launch("Microsoft Edge") },
    "ficheiros": { let p = Process(); p.executableURL = URL(fileURLWithPath: "/usr/bin/open"); p.arguments = ["-a", "Finder", NSHomeDirectory()]; try? p.run() },
    "mover_ambiente_anterior": { actMoveToDesk(.left) }, "mover_ambiente_seguinte": { actMoveToDesk(.right) },
    "mover_ambiente_1": { actMoveToDesk(number: 1) },
    "mover_ambiente_2": { actMoveToDesk(number: 2) },
    "mover_ambiente_3": { actMoveToDesk(number: 3) },
    "mover_ambiente_4": { actMoveToDesk(number: 4) },
    "mover_ambiente_5": { actMoveToDesk(number: 5) },
    "mover_ambiente_6": { actMoveToDesk(number: 6) },
    "mover_ambiente_7": { actMoveToDesk(number: 7) },
    "mover_ambiente_8": { actMoveToDesk(number: 8) },
    "mover_ambiente_9": { actMoveToDesk(number: 9) },
    "pausa": { actPause() }, "configuracoes": { showSettings() },
]

var tapRef: CFMachPort?
let keyCallback: CGEventTapCallBack = { _, type, event, _ in
    if type == .tapDisabledByTimeout || type == .tapDisabledByUserInput {
        if let t = tapRef { CGEvent.tapEnable(tap: t, enable: true) }
        return Unmanaged.passUnretained(event)
    }
    // No Windows App (RDP): desfaz a troca Ctrl<->Cmd do Ducky, para o PC receber as teclas como estão
    // gravadas (Ctrl físico = Ctrl, Win físico = Win)
    guard type == .keyDown else { return Unmanaged.passUnretained(event) }
    let f = event.flags
    // (a borda já pertence a cada desktop e sai a deslizar com ele; não é preciso escondê-la aqui)
    if recordingShortcut { return Unmanaged.passUnretained(event) }       // a gravar um atalho nas Configurações
    if isPassThrough() { return Unmanaged.passUnretained(event) }
    let code = event.getIntegerValueField(.keyboardEventKeycode)
    let combo = Combo(mods: modsOf(f), key: UInt16(code))
    guard combo.mods != 0, let id = comboToAction[combo], let act = actions[id] else { return Unmanaged.passUnretained(event) }
    if paused && id != "pausa" { return Unmanaged.passUnretained(event) }
    DispatchQueue.main.async(execute: act)
    return nil
}

// MARK: - Observar janelas
var observers: [pid_t: AXObserver] = [:]
let axCallback: AXObserverCallback = { _, element, notif, _ in
    let n = notif as String
    if n == kAXFocusedWindowChangedNotification || n == kAXMainWindowChangedNotification {
        var id: CGWindowID = 0
        if _AXUIElementGetWindow(element, &id) == .success {
            lastFocused = id
            if let p = axPoint(element, kAXPositionAttribute), let sz = axSize(element, kAXSizeAttribute) { lastFocusedFrame = CGRect(origin: p, size: sz) }
        }
        DispatchQueue.main.async { refreshBorder() }
        return
    }
    if n == kAXWindowMovedNotification || n == kAXWindowResizedNotification {
        // movida pelo utilizador → volta ao lugar quando largar (não reage aos nossos próprios movimentos)
        if animTimer != nil { return }
        if NSEvent.pressedMouseButtons & 1 != 0 { DispatchQueue.main.async { startDragFollow() }; return }
        DispatchQueue.main.async { refreshBorder() }
        if Date().timeIntervalSince(lastApply) < 0.4 { return }
        scheduleRetile(0.35); return
    }
    if n == kAXUIElementDestroyedNotification || n == kAXWindowMiniaturizedNotification || n == kAXApplicationHiddenNotification {
        hideBorderIfTargetGone()
    }
    scheduleRetile()
}

// A borda desaparece com a janela: verifica logo (e mais 2 vezes, enquanto a janela se fecha)
func hideBorderIfTargetGone() {
    for d in [0.0, 0.04, 0.12] {
        DispatchQueue.main.asyncAfter(deadline: .now() + d) {
            guard borderTarget != 0 else { return }
            let info = (CGWindowListCopyWindowInfo([.optionIncludingWindow], borderTarget) as? [[String: Any]])?.first
            let onScreen = (info?[kCGWindowIsOnscreen as String] as? Bool) ?? false
            if info == nil || !onScreen { moveBorder(to: nil, animated: false) }
        }
    }
}

func observe(_ app: NSRunningApplication) {
    let pid = app.processIdentifier
    guard app.activationPolicy == .regular, observers[pid] == nil else { return }
    var obs: AXObserver?
    guard AXObserverCreate(pid, axCallback, &obs) == .success, let o = obs else { return }
    let ax = AXUIElementCreateApplication(pid)
    for n in [kAXWindowCreatedNotification, kAXUIElementDestroyedNotification, kAXWindowMiniaturizedNotification,
              kAXWindowDeminiaturizedNotification, kAXFocusedWindowChangedNotification, kAXMainWindowChangedNotification,
              kAXWindowMovedNotification, kAXWindowResizedNotification, kAXApplicationHiddenNotification, kAXApplicationShownNotification] {
        AXObserverAddNotification(o, ax, n as CFString, nil)
    }
    CFRunLoopAddSource(CFRunLoopGetMain(), AXObserverGetRunLoopSource(o), .defaultMode)
    observers[pid] = o
}

// MARK: - Arranque
// Pede a permissão no máximo uma vez a cada 10 min (o launchd reinicia-nos a cada 5 s enquanto não há permissão).
loadConfig()
let lastAXPrompt = prefs.double(forKey: "lastAXPrompt")
let shouldPromptAX = Date().timeIntervalSince1970 - lastAXPrompt > 600
let opts = [kAXTrustedCheckOptionPrompt.takeUnretainedValue() as String: shouldPromptAX] as CFDictionary
if shouldPromptAX && !AXIsProcessTrusted() { prefs.set(Date().timeIntervalSince1970, forKey: "lastAXPrompt") }
if !AXIsProcessTrustedWithOptions(opts) { log("falta permissão de Acessibilidade") }
// O macOS só reconhece a autorização num processo novo: sai e o launchd volta a abrir-nos.
if !AXIsProcessTrusted() { log("à espera de permissão… (reinicio automático)"); sleep(4); exit(1) }

let mask = CGEventMask((1 << CGEventType.keyDown.rawValue) | (1 << CGEventType.keyUp.rawValue) | (1 << CGEventType.flagsChanged.rawValue))
// Tap ao nível do hardware (antes de o macOS tratar os seus atalhos): no RDP, desfaz a troca Ctrl<->Cmd
// tecla a tecla, conforme a app que está à frente NESSE momento. Assim o Ctrl+Alt+setas físico chega ao
// Windows como Ctrl+Alt+setas e o macOS nem o vê como "mudar de desktop" — sem desligar atalhos do sistema.
var hidTapRef: CFMachPort?
let hidCallback: CGEventTapCallBack = { _, type, event, _ in
    if type == .tapDisabledByTimeout || type == .tapDisabledByUserInput {
        if let t = hidTapRef { CGEvent.tapEnable(tap: t, enable: true) }
        return Unmanaged.passUnretained(event)
    }
    // Atalhos de mudar de desktop (Ctrl+Alt+←/→ físico = Cmd+Opt; Win+1…9 = Control+número): a borda some
    // logo no início do deslize (o macOS não avisa quando o deslize começa, só quando acaba)
    if type == .keyDown {
        let f0 = event.flags, c0 = event.getIntegerValueField(.keyboardEventKeycode)
        let desk = (f0.contains(.maskCommand) && f0.contains(.maskAlternate) && !f0.contains(.maskControl) && !f0.contains(.maskShift) && (c0 == 123 || c0 == 124))
            || (f0.contains(.maskControl) && !f0.contains(.maskCommand) && !f0.contains(.maskAlternate) && !f0.contains(.maskShift) && [18, 19, 20, 21, 23, 22, 26, 28, 25].contains(c0))
        if desk && NSWorkspace.shared.frontmostApplication?.bundleIdentifier != rdpBundle {
            DispatchQueue.main.async {
                moveBorder(to: nil, animated: false)
                DispatchQueue.main.asyncAfter(deadline: .now() + 0.9) { if borderNow == nil { refreshBorder(force: true) } }  // se não mudou de desktop
            }
        }
    }
    guard rdpRawKeys, !recordingShortcut,
          NSWorkspace.shared.frontmostApplication?.bundleIdentifier == rdpBundle else { return Unmanaged.passUnretained(event) }
    let f = event.flags, c = event.getIntegerValueField(.keyboardEventKeycode)
    // Ctrl+Alt+←/→ físico (= Cmd+Opt+setas, sem Win) fica SEMPRE para o Mac: muda de desktop e serve para
    // sair do RDP. Não é trocado, por isso o macOS apanha-o como o atalho nativo de mudar de desktop.
    if (type == .keyDown || type == .keyUp) && f.contains(.maskCommand) && f.contains(.maskAlternate) && !f.contains(.maskControl) && (c == 123 || c == 124) {
        return Unmanaged.passUnretained(event)
    }
    if event.getIntegerValueField(.eventSourceUserData) == 0x4D4F5341 { return Unmanaged.passUnretained(event) }  // as nossas
    swapCtrlCmd(event)
    return Unmanaged.passUnretained(event)
}
let hidMask = CGEventMask((1 << CGEventType.keyDown.rawValue) | (1 << CGEventType.keyUp.rawValue) | (1 << CGEventType.flagsChanged.rawValue))
hidTapRef = CGEvent.tapCreate(tap: .cghidEventTap, place: .headInsertEventTap, options: .defaultTap,
                              eventsOfInterest: hidMask, callback: hidCallback, userInfo: nil)
if let t = hidTapRef { CFRunLoopAddSource(CFRunLoopGetMain(), CFMachPortCreateRunLoopSource(nil, t, 0), .commonModes); CGEvent.tapEnable(tap: t, enable: true) }
else { log("aviso: sem acesso ao teclado ao nível do hardware") }

while tapRef == nil {
    tapRef = CGEvent.tapCreate(tap: .cgSessionEventTap, place: .headInsertEventTap, options: .defaultTap,
                               eventsOfInterest: mask, callback: keyCallback, userInfo: nil)
    if tapRef == nil { log("à espera de permissão para o teclado…"); sleep(5) }
}
CFRunLoopAddSource(CFRunLoopGetMain(), CFMachPortCreateRunLoopSource(nil, tapRef, 0), .commonModes)
CGEvent.tapEnable(tap: tapRef!, enable: true)

NSWorkspace.shared.runningApplications.forEach(observe)
let nc = NSWorkspace.shared.notificationCenter
nc.addObserver(forName: NSWorkspace.didLaunchApplicationNotification, object: nil, queue: .main) { n in
    if let a = n.userInfo?[NSWorkspace.applicationUserInfoKey] as? NSRunningApplication {
        DispatchQueue.main.asyncAfter(deadline: .now() + 0.5) { observe(a); scheduleRetile() }
    }
}
nc.addObserver(forName: NSWorkspace.didTerminateApplicationNotification, object: nil, queue: .main) { n in
    if let a = n.userInfo?[NSWorkspace.applicationUserInfoKey] as? NSRunningApplication { observers[a.processIdentifier] = nil }
    hideBorderIfTargetGone()
    scheduleRetile()
}
nc.addObserver(forName: NSWorkspace.didActivateApplicationNotification, object: nil, queue: .main) { _ in
    updateRDPState()
    DispatchQueue.main.asyncAfter(deadline: .now() + 0.05) { refreshBorder() }
}
nc.addObserver(forName: NSWorkspace.activeSpaceDidChangeNotification, object: nil, queue: .main) { _ in
    // a borda antiga ficou no desktop anterior; cria-se outra no desktop novo
    moveBorder(to: nil, animated: false)
    borderNow = nil; borderScreen = nil; borderTarget = 0
    // (já não mexe no foco: a causa dos saltos para o Teams era o refocusIfLost, corrigido;
    //  mexer aqui roubava o foco às apps abertas pela Dock)
    // o macOS só avisa no fim do deslize: mostra logo, e confirma duas vezes enquanto o foco assenta
    suppressBorderUntil = .distantPast
    refreshBorder(force: true)
    for d in [0.06, 0.2] { DispatchQueue.main.asyncAfter(deadline: .now() + d) { refreshBorder(force: true) } }
}
for name in [NSWorkspace.activeSpaceDidChangeNotification, NSWorkspace.didHideApplicationNotification, NSWorkspace.didUnhideApplicationNotification] {
    nc.addObserver(forName: name, object: nil, queue: .main) { _ in scheduleRetile(0.02) }
}
NotificationCenter.default.addObserver(forName: NSApplication.didChangeScreenParametersNotification, object: nil, queue: .main) { _ in scheduleRetile(0.5) }

let app = NSApplication.shared
app.setActivationPolicy(.accessory)
setupStatusItem()
// Arrastar pela barra de título: a janela anda exatamente com o rato, por isso a borda
// é colocada a partir da posição do rato em cada evento (sem esperar pelo WindowServer).
var dragOffset: CGPoint?          // borda.origem - rato, em coordenadas AX
var dragSize: CGSize = .zero
func mouseAX() -> CGPoint { let m = NSEvent.mouseLocation; return CGPoint(x: m.x, y: primaryHeight() - m.y) }
func onMouseDown() {
    dragOffset = nil
    guard borderTarget != 0, let r = cgBounds(borderTarget) else { return }
    let m = mouseAX()
    // zona de arrasto: a parte de cima da janela (barra de título / barra de ferramentas)
    if borderTargetIsFront() && r.contains(m) && m.y < r.minY + 60 { dragOffset = CGPoint(x: r.minX - m.x, y: r.minY - m.y); dragSize = r.size }
}
// global = janelas das outras apps; local = janelas do próprio Mosaico (ex.: Configurações)
NSEvent.addGlobalMonitorForEvents(matching: [.leftMouseDown]) { _ in onMouseDown() }
NSEvent.addLocalMonitorForEvents(matching: [.leftMouseDown]) { e in
    onMouseDown()
    // janelas do próprio Mosaico: o arrasto é feito pelo sistema e não chegam eventos de arrasto,
    // por isso lê-se a posição da janela a cada frame enquanto o botão estiver carregado
    if dragOffset != nil, dragTimer == nil {
        dragOffset = nil
        startDragFollow(predicted: false)
    }
    return e
}
// só segue arrastos da janela que tem a borda, da app que está à frente, e só se ela se mexer mesmo
func borderTargetIsFront() -> Bool {
    guard borderTarget != 0, borderNow != nil, let front = NSWorkspace.shared.frontmostApplication else { return false }
    let info = (CGWindowListCopyWindowInfo([.optionIncludingWindow], borderTarget) as? [[String: Any]])?.first
    let owner = info?[kCGWindowOwnerPID as String] as? pid_t
    return owner == front.processIdentifier || owner == getpid()
}
func onMouseDragged() {
    if !borderTargetIsFront() { dragOffset = nil; return }
    if let off = dragOffset {
        let m = mouseAX()
        let r = CGRect(origin: CGPoint(x: m.x + off.x, y: m.y + off.y), size: dragSize)
        borderTimer?.invalidate(); borderTimer = nil
        borderNow = r; showBorder(r)
        if dragTimer == nil { startDragFollow(predicted: true) }
    } else if dragTimer == nil && borderTarget != 0 { startDragFollow(predicted: false) }
}
NSEvent.addGlobalMonitorForEvents(matching: [.leftMouseDragged]) { _ in onMouseDragged() }
// Foco segue o rato: quando o ponteiro pára ~70 ms sobre outra janela, essa janela fica ativa
var ffmWork: DispatchWorkItem?
// global = quando outra app está ativa; local = quando o próprio Mosaico (Configurações) está ativo
NSEvent.addGlobalMonitorForEvents(matching: [.mouseMoved]) { _ in onMouseMoved() }
NSEvent.addLocalMonitorForEvents(matching: [.mouseMoved]) { e in onMouseMoved(); return e }
func onMouseMoved() {
    guard focusFollowsMouse, !paused, NSEvent.pressedMouseButtons == 0 else { return }
    ffmWork?.cancel()
    let w = DispatchWorkItem {
        if NSEvent.pressedMouseButtons != 0 { return }   // (funciona também a partir do RDP, para poderes sair dele com o rato)
        let m = mouseAX()
        // janela visível mais à frente debaixo do ponteiro (ordem do WindowServer)
        let list = CGWindowListCopyWindowInfo([.optionOnScreenOnly, .excludeDesktopElements], kCGNullWindowID) as? [[String: Any]] ?? []
        for i in list {
            guard let b = i[kCGWindowBounds as String] as? [String: CGFloat],
                  let r = CGRect(dictionaryRepresentation: b as CFDictionary), r.contains(m) else { continue }
            if (i[kCGWindowLayer as String] as? Int) != 0 { if (i[kCGWindowOwnerPID as String] as? pid_t) == getpid() { continue }; return }  // menus, Dock, etc.
            guard let id = i[kCGWindowNumber as String] as? CGWindowID else { return }
            if id == borderTarget || id == focusedWindowID() { return }
            // Entre janelas da mesma app sem atalhos (ex.: os 3 ecrãs do RDP) o Mosaico não mexe no foco:
            // é a própria app que gere as suas janelas
            if let opid = i[kCGWindowOwnerPID as String] as? pid_t, opid == NSWorkspace.shared.frontmostApplication?.processIdentifier,
               passThroughApps.contains(NSRunningApplication(processIdentifier: opid)?.bundleIdentifier ?? "") { return }
            if cache[id] == nil && !unknownChecked.contains(id) { unknownChecked.insert(id); _ = current() }
            if let win = cache[id] {
                borderTarget = win.id
                moveBorder(to: r, animated: true)
                focus(win)
            } else if let pid = i[kCGWindowOwnerPID as String] as? pid_t, pid != getpid(),
                      NSRunningApplication(processIdentifier: pid)?.activationPolicy == .regular,
                      pid != NSWorkspace.shared.frontmostApplication?.processIdentifier,
                      r.width >= minSize.width, r.height >= minSize.height {
                // janela fora do mosaico (ex.: RDP em ecrã inteiro nativo): dá-lhe o foco e a borda sai
                moveBorder(to: nil, animated: false)
                focusRaw(pid, id)
            }
            return
        }
    }
    ffmWork = w
    DispatchQueue.main.asyncAfter(deadline: .now() + 0.07, execute: w)
}
NSEvent.addLocalMonitorForEvents(matching: [.leftMouseDragged]) { e in onMouseDragged(); return e }
// Ponteiro a seguir o foco do PC por RDP: o Mosaico do Windows envia por UDP
//   "MOSAICO CURSOR <x> <y> <L,T,R,B;L,T,R,B;...>"  (coordenadas do ambiente de trabalho virtual do Windows,
//   e os retângulos dos monitores do PC) para a porta 47811 deste Mac. O Mac põe o seu ponteiro no ponto
//   correspondente da janela do Windows App desse monitor (só aceita do IP do PC e com o RDP à frente).
let cursorPort: UInt16 = UInt16(prefs.integer(forKey: "rdpCursorPort") == 0 ? 47811 : prefs.integer(forKey: "rdpCursorPort"))
// IP do PC (ex.: defaults write pt.bruno.mosaico rdpCursorFrom 192.168.1.50). Vazio = desligado.
var rdpCursorFrom: String { prefs.string(forKey: "rdpCursorFrom") ?? "" }
func rdpWindowsByX() -> [CGRect] {
    let list = CGWindowListCopyWindowInfo([.optionOnScreenOnly, .excludeDesktopElements], kCGNullWindowID) as? [[String: Any]] ?? []
    var out: [CGRect] = []
    for i in list where (i[kCGWindowLayer as String] as? Int) == 0 {
        guard let pid = i[kCGWindowOwnerPID as String] as? pid_t,
              NSRunningApplication(processIdentifier: pid)?.bundleIdentifier == rdpBundle,
              let b = i[kCGWindowBounds as String] as? [String: CGFloat],
              let r = CGRect(dictionaryRepresentation: b as CFDictionary), r.width > 400, r.height > 300 else { continue }
        out.append(r)
    }
    return out.sorted { $0.minX < $1.minX }
}
func handleRemoteCursor(_ msg: String) {
    let parts = msg.split(separator: " ")
    guard parts.count >= 5, parts[0] == "MOSAICO", parts[1] == "CURSOR", let x = Double(parts[2]), let y = Double(parts[3]) else { return }
    guard NSWorkspace.shared.frontmostApplication?.bundleIdentifier == rdpBundle else { return }
    let mons: [CGRect] = parts[4].split(separator: ";").compactMap { m in
        let v = m.split(separator: ",").compactMap { Double($0) }; guard v.count == 4 else { return nil }
        return CGRect(x: v[0], y: v[1], width: v[2] - v[0], height: v[3] - v[1])
    }.sorted { $0.minX < $1.minX }
    let wins = rdpWindowsByX()
    guard let mi = mons.firstIndex(where: { $0.contains(CGPoint(x: x, y: y)) }) else { return }
    let m = mons[mi]
    // um monitor do PC por janela do Windows App (ecrã inteiro em vários monitores); com uma só janela, escala tudo
    let target: CGRect; let src: CGRect
    if wins.count == mons.count { target = wins[mi]; src = m }
    else if let w = wins.first { target = w; src = mons.reduce(mons[0]) { $0.union($1) } }
    else { return }
    let fx = (x - src.minX) / src.width, fy = (y - src.minY) / src.height
    let p = CGPoint(x: target.minX + fx * target.width, y: target.minY + fy * target.height)
    DispatchQueue.main.async { CGWarpMouseCursorPosition(p); CGAssociateMouseAndMouseCursorPosition(1) }
}
func startCursorListener() {
    if rdpCursorFrom.isEmpty { return }
    let fd = socket(AF_INET, SOCK_DGRAM, 0); guard fd >= 0 else { return }
    var addr = sockaddr_in(); addr.sin_family = sa_family_t(AF_INET); addr.sin_port = cursorPort.bigEndian; addr.sin_addr.s_addr = INADDR_ANY
    let ok = withUnsafePointer(to: &addr) { $0.withMemoryRebound(to: sockaddr.self, capacity: 1) { bind(fd, $0, socklen_t(MemoryLayout<sockaddr_in>.size)) } }
    guard ok == 0 else { log("ponteiro RDP: porta \(cursorPort) ocupada"); return }
    log("ponteiro RDP: à escuta na porta UDP \(cursorPort) (só de \(rdpCursorFrom))")
    Thread.detachNewThread {
        var buf = [UInt8](repeating: 0, count: 2048)
        while true {
            var from = sockaddr_in(); var len = socklen_t(MemoryLayout<sockaddr_in>.size)
            let n = withUnsafeMutablePointer(to: &from) { $0.withMemoryRebound(to: sockaddr.self, capacity: 1) { recvfrom(fd, &buf, buf.count, 0, $0, &len) } }
            guard n > 0 else { continue }
            let ip = String(cString: inet_ntoa(from.sin_addr))
            guard ip == rdpCursorFrom else { continue }
            if let s = String(bytes: buf[0..<n], encoding: .utf8) { handleRemoteCursor(s.trimmingCharacters(in: .whitespacesAndNewlines)) }
        }
    }
}
startCursorListener()
// Mission Control: as camadas da borda são janelas e o macOS mostra-as lá como "Mosaico".
// Enquanto o Mission Control está aberto (a Dock põe janelas na camada 20), as bordas ficam invisíveis.
var missionControlOpen = false
Timer.scheduledTimer(withTimeInterval: 0.08, repeats: true) { _ in
    let list = CGWindowListCopyWindowInfo([.optionOnScreenOnly], kCGNullWindowID) as? [[String: Any]] ?? []
    let open = list.contains { ($0[kCGWindowOwnerName as String] as? String) == "Dock" && ($0[kCGWindowLayer as String] as? Int) == 20 }
    if open != missionControlOpen {
        missionControlOpen = open
        for o in overlays.values { o.win.alphaValue = open ? 0 : 1 }
    }
}
// Vigilante (cada 2 s): se o sistema desligou algum "tap" de teclado/rato, ou a borda devia estar
// à vista e não está, repõe e regista no log. Evita ficar sem borda/foco até mexer nas Configurações.
Timer.scheduledTimer(withTimeInterval: 2.0, repeats: true) { _ in
    if let t = tapRef, !CGEvent.tapIsEnabled(tap: t) { CGEvent.tapEnable(tap: t, enable: true); log("vigilante: tap de teclado religado") }
    if let t = hidTapRef, !CGEvent.tapIsEnabled(tap: t) { CGEvent.tapEnable(tap: t, enable: true); log("vigilante: tap de hardware religado") }
    guard borderOn, !paused, !missionControlOpen, dragTimer == nil, animTimer == nil else { return }
    if let k = borderScreen, let o = overlays[k], !o.grad.isHidden {
        if o.win.alphaValue < 1 || !o.win.isVisible { o.win.alphaValue = 1; o.win.orderFrontRegardless(); log("vigilante: camada da borda reposta") }
        return
    }
    // sem borda à vista: há uma janela com foco que a devia ter?
    if NSWorkspace.shared.frontmostApplication?.processIdentifier != getpid(), let id = focusedWindowID(), cache[id] != nil, !isPassThrough(), (cache[id].map { isTiled($0) || floating.contains($0.id) } ?? false) {
        log("vigilante: borda em falta, a repor")
        refreshBorder(force: true)
    }
}
updateRDPState()
NotificationCenter.default.addObserver(forName: NSApplication.willTerminateNotification, object: nil, queue: nil) { _ in
    writeHotkeys(enabled: true)
}
signal(SIGTERM) { _ in
    // launchd pára-nos com SIGTERM: repor os atalhos do macOS antes de sair
    writeHotkeys(enabled: true)
    exit(0)
}
retile()
log("ativo (gap \(gap), borda \(borderOn))")
app.run()
