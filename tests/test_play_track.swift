// The settings panel's playback colours and sample counts: make -C mac test-panel
@main struct TestPlayTrack {
    static func main() {
        func ck(_ ok: Bool, line: Int = #line) { if !ok { fatalError("line \(line)") } }
        ck(PlayTrack.forecast(20_000, 500) == 0 && PlayTrack.forecast(2_000, 500) == 3 && PlayTrack.forecast(2_000, 250) == 2)
        ck(PlayTrack.forecast(500_000, 4000) == 0 && PlayTrack.forecast(350, 125) == 3 && PlayTrack.forecast(1_000, 1000) == 3)
        ck(PlayTrack.forecast(12_000, 3000) == 1)   // between measured ones: 10 ms with 2 ms sends
        var t = PlayTrack()
        for s in 0...10 { t.update(key: "a", playing: true, count: 7, now: Double(s)) }
        ck(t.level(2_000, 250) == 2)                // the start isn't counted; not 20 s yet: the forecast
        for s in 11...23 { t.update(key: "a", playing: true, count: 7, now: Double(s)) }
        ck(t.level(2_000, 250) == 0)                // 20 s clean: the receiver knows better
        t.update(key: "a", playing: true, count: 8, now: 24); ck(t.level(2_000, 250) == 1)   // a gap shows at once
        t.update(key: "a", playing: true, count: 300, now: 25); ck(t.level(2_000, 250) == 3)
        t.update(key: "a", playing: false, count: 0, now: 26); ck(t.level(2_000, 250) == 0)  // stopped
        t.update(key: "b", playing: true, count: 0, now: 27); ck(t.level(5_000, 125) == 2)   // another setting: its forecast
        ck(t.level(1_000, 1000) == 3)               // can't hold two sends, whatever was counted
        ck(EtaPanel.samples(20_000, 44_100) == 882 && EtaPanel.samples(20_000, 192_000) == 3840 && EtaPanel.samples(500_000, 768_000) == 384_000)
        print("ok   playback colours and sample counts")
    }
}
