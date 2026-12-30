import AppKit
import SwiftUI
struct Sheet: View {
    let dark: Bool
    var body: some View {
        VStack(spacing: 10) {
            ForEach(PlayMode.allCases, id: \.self) { m in ModeSlider(mode: m, modes: PlayMode.allCases, aheadWhy: nil) { _ in } }
        }.frame(width: 340).padding(16).background(dark ? Color(white: 0.13) : Color(white: 0.96)).environment(\.colorScheme, dark ? .dark : .light)
    }
}
@main struct Probe {
    @MainActor static func main() {
        let a = CommandLine.arguments, out = a[1], how = a[2], dark = a[3] == "dark"
        NSApplication.shared.setActivationPolicy(.accessory)
        func save(_ b: NSBitmapImageRep) { try! b.representation(using: .png, properties: [:])!.write(to: URL(fileURLWithPath: "\(out)-\(how)-\(a[3]).png")) }
        if how == "render" { let r = ImageRenderer(content: Sheet(dark: dark)); r.scale = 2; save(NSBitmapImageRep(cgImage: r.cgImage!)); return }
        let v = NSHostingView(rootView: Sheet(dark: dark).environment(\.displayScale, 2)); v.frame.size = v.fittingSize
        let win = NSWindow(contentRect: v.frame, styleMask: .borderless, backing: .buffered, defer: false)
        win.appearance = NSAppearance(named: dark ? .darkAqua : .aqua); win.contentView = v; win.center()
        if how == "cache" {
            v.layoutSubtreeIfNeeded(); RunLoop.main.run(until: Date() + 1)
            let b = NSBitmapImageRep(bitmapDataPlanes: nil, pixelsWide: Int(v.bounds.width * 4), pixelsHigh: Int(v.bounds.height * 4), bitsPerSample: 8, samplesPerPixel: 4, hasAlpha: true, isPlanar: false, colorSpaceName: .deviceRGB, bytesPerRow: 0, bitsPerPixel: 0)!
            b.size = v.bounds.size; v.cacheDisplay(in: v.bounds, to: b); save(b); return
        }
        win.orderFrontRegardless(); RunLoop.main.run(until: Date() + 2)
        let p = Process(); p.executableURL = URL(fileURLWithPath: "/usr/sbin/screencapture"); p.arguments = ["-x", "-o", "-l\(win.windowNumber)", "\(out)-window-\(a[3]).png"]; try? p.run(); p.waitUntilExit()
    }
}
