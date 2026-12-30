@main struct Table {
    @MainActor static func main() {
        setvbuf(stdout, nil, _IONBF, 0)
        func say(_ what: String) { for s in [1.0, 2.0] { print(what, "@\(Int(s))x", PlayMode.allCases.map { m in let i = ink(m, scale: s); return "\(i.high) x \(i.wide) mid \(i.middle)" }) } }
        for d in stride(from: -1.0, through: 1.0, by: 0.25) { PlayMode.table = [(12.9, .regular, d), (14.1, .semibold, d), (15.6, .semibold, d), (12.35, .regular, d)]; say("down \(d)") }
        for w in [NSFont.Weight.medium, .semibold, .bold] { for z in [15.0, 15.6, 16.2, 16.8] { PlayMode.table = [(12.9, .regular, 0), (14.1, .semibold, 0), (z, w, 0), (12.35, .regular, 0)]; say("waves \(z) \(w.rawValue)") } }
    }
}
