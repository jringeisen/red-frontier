// Draws packaging/dmg-background.tiff (normal and sharp screens). Text in Inter, like the game.
// Run: swift tools/make_dmg_background.swift <output folder> <Inter font file, for example the one inside Blender.app>
import AppKit
guard let inter = (CTFontManagerCreateFontDescriptorsFromURL(URL(fileURLWithPath: CommandLine.arguments[2]) as CFURL) as? [CTFontDescriptor])?.first else { fatalError("Not a font") }
func font(_ size: CGFloat, _ weight: Int) -> NSFont { // 'wght' of the variable font
    let d = CTFontDescriptorCreateCopyWithAttributes(inter, [kCTFontVariationAttribute: [0x77676874: weight]] as CFDictionary)
    return CTFontCreateWithFontDescriptor(d, size, nil) as NSFont
}
func draw(_ scale: CGFloat) -> Data {
    let w = 640, h = 520
    let rep = NSBitmapImageRep(bitmapDataPlanes: nil, pixelsWide: w * Int(scale), pixelsHigh: h * Int(scale), bitsPerSample: 8, samplesPerPixel: 4, hasAlpha: true, isPlanar: false, colorSpaceName: .deviceRGB, bytesPerRow: 0, bitsPerPixel: 0)!
    rep.size = NSSize(width: w, height: h)
    NSGraphicsContext.saveGraphicsState()
    NSGraphicsContext.current = NSGraphicsContext(bitmapImageRep: rep)
    // A middle tone: Finder writes the names in black or white, both must be readable
    NSGradient(starting: NSColor(srgbRed: 0.75, green: 0.40, blue: 0.22, alpha: 1), ending: NSColor(srgbRed: 0.84, green: 0.52, blue: 0.32, alpha: 1))!.draw(in: NSRect(x: 0, y: 0, width: w, height: h), angle: 90)
    let centre = NSMutableParagraphStyle(); centre.alignment = .center
    func text(_ s: String, _ y: CGFloat, _ size: CGFloat, _ weight: Int) {
        s.draw(in: NSRect(x: 0, y: CGFloat(h) - y - size * 1.4, width: CGFloat(w), height: size * 1.5), withAttributes: [.font: font(size, weight), .foregroundColor: NSColor.white, .paragraphStyle: centre])
    }
    text("Red Frontier", 28, 30, 600)
    text("Drag the rover onto the Applications folder", 72, 16, 400)
    NSColor(white: 1, alpha: 0.9).setStroke()
    let y = CGFloat(h) - 215, p = NSBezierPath()
    p.lineWidth = 7; p.lineCapStyle = .round; p.lineJoinStyle = .round
    p.move(to: NSPoint(x: 278, y: y)); p.line(to: NSPoint(x: 362, y: y))
    p.move(to: NSPoint(x: 338, y: y + 22)); p.line(to: NSPoint(x: 362, y: y)); p.line(to: NSPoint(x: 338, y: y - 22))
    p.stroke()
    NSGraphicsContext.restoreGraphicsState()
    return rep.representation(using: .png, properties: [:])!
}
print(font(16, 400).fontName)
let dir = CommandLine.arguments[1]
try draw(1).write(to: URL(fileURLWithPath: dir + "/bg.png"))
try draw(2).write(to: URL(fileURLWithPath: dir + "/bg@2x.png"))
