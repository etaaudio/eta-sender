import AppKit
import SwiftUI
@MainActor func ink<V: View>(_ v: V, _ scale: CGFloat = 8) -> (CGRect, Double) {
    let r = ImageRenderer(content: v.frame(width: 60, height: 40)); r.scale = scale
    guard let c = r.cgImage else { return (.null, 0) }
    let w = c.width, h = c.height; var px = [UInt8](repeating: 0, count: w * h * 4)
    CGContext(data: &px, width: w, height: h, bitsPerComponent: 8, bytesPerRow: w * 4, space: CGColorSpaceCreateDeviceRGB(), bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!.draw(c, in: CGRect(x: 0, y: 0, width: w, height: h))
    var x0 = w, x1 = 0, y0 = h, y1 = 0, sum = 0.0
    for y in 0..<h { for x in 0..<w { let a = px[(y * w + x) * 4 + 3]; sum += Double(a) / 255; if a > 127 { x0 = min(x0, x); x1 = max(x1, x + 1); y0 = min(y0, y); y1 = max(y1, y + 1) } } }
    return (CGRect(x: CGFloat(x0) / scale, y: CGFloat(y0) / scale, width: CGFloat(x1 - x0) / scale, height: CGFloat(y1 - y0) / scale), sum / Double(scale * scale))
}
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
        let out = CommandLine.arguments[1], app = NSApplication.shared
        app.setActivationPolicy(.accessory)
        func save(_ c: CGImage?, _ n: String) { if let c { try! NSBitmapImageRep(cgImage: c).representation(using: .png, properties: [:])!.write(to: URL(fileURLWithPath: "\(out)/\(n).png")) } else { print("no image", n) } }
        for dark in [false, true] {
            let n = dark ? "dark" : "light"
            let r = ImageRenderer(content: Sheet(dark: dark)); r.scale = 2; save(r.cgImage, "render-\(n)")
            let v = NSHostingView(rootView: Sheet(dark: dark)); v.frame.size = v.fittingSize
            let win = NSWindow(contentRect: v.frame, styleMask: .borderless, backing: .buffered, defer: false)
            win.appearance = NSAppearance(named: dark ? .darkAqua : .aqua); win.contentView = v; win.center(); win.orderFrontRegardless()
            RunLoop.main.run(until: Date() + 2)
            let p = Process(); p.executableURL = URL(fileURLWithPath: "/usr/sbin/screencapture"); p.arguments = ["-x", "-o", "-l\(win.windowNumber)", "\(out)/window-\(n).png"]; try? p.run(); p.waitUntilExit()
            win.orderOut(nil)
        }
        for m in PlayMode.allCases {
            let i = NSImage(systemSymbolName: m.icon, accessibilityDescription: nil)!
            print("==", m.icon, "size", i.size, "align", i.alignmentRect)
            print("now", ink(Image(systemName: m.icon).symbolVariant(.fill).frame(height: 17)))
            for (n, w) in [("regular", Font.Weight.regular), ("medium", .medium), ("semibold", .semibold), ("bold", .bold), ("heavy", .heavy)] {
                print("size13", n, ink(Image(systemName: m.icon).symbolVariant(.fill).font(.system(size: 13, weight: w))))
                print("fit15", n, ink(Image(systemName: m.icon).resizable().scaledToFit().symbolVariant(.fill).font(.system(size: 13, weight: w)).frame(height: 15)))
            }
        }
        let table = ImageRenderer(content: VStack { ForEach([Font.Weight.regular, .medium, .semibold, .bold, .heavy], id: \.self) { w in HStack(spacing: 20) { ForEach(PlayMode.allCases, id: \.self) { m in Image(systemName: m.icon).resizable().scaledToFit().symbolVariant(.fill).font(.system(size: 13, weight: w)).frame(height: 15).frame(width: 30) } } } }.padding().background(.white))
        table.scale = 4; save(table.cgImage, "weights")
    }
}
