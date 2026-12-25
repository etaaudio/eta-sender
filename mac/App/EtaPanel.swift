// ETA's settings and status panel, for ETA Player and BAE Player. SPDX-License-Identifier: MIT
//
// The app brings a `Player` (tests/panel_stub.swift is the smallest one): etad's status, peers and interfaces as
// it answers them on its status socket, and run(_:), which sends it a command (eta-protocol/docs/status-socket.md).
import SwiftUI

/// eta-tui's sender view and settings.
struct EtaPanel: View {
    @ObservedObject var p: Player
    var underReceiver: AnyView?   // the app's own row under the paired receiver (ETA Player: Check for update)
    @State private var confirmUnpair = false
    @State private var otherDacs = false   // the receiver's unused DACs, folded away
    @State private var track = PlayTrack()

    /// Ready-made pairs: name, buffer and send cycle in us (eta-tui's DEFAULTS). Any other pair is the user's own.
    static let defaults: [(String, Int, Int)] = [("ETA: 20 ms buffer, 0.5 ms sends (live)", 20_000, 500), ("Smooth: 300 ms buffer, 4 ms sends (fewest packets, 0.3 s behind)", 300_000, 4_000)]
    /// The cycle to set once the receiver holds this buffer: before, etad refuses a long one. Given up after 5 s.
    @State private var wantCycle: (buffer: Int, cycle: Int, until: Double)?

    static let cycles: [(Int, String)] = [(125, "125 µs: for buffers under 1 ms"), (250, "250 µs: steadiest wired"), (500, "500 µs: default"), (1000, "1 ms"),
                                          (2000, "2 ms: lighter load"), (3000, "3 ms"), (4000, "4 ms: Wi-Fi")]
    /// us; those the receiver can't do are left out, and the line below the picture says so: under 10 ms they show only when the receiver offers them (eta-tui's BUFFERS)
    static let buffers: [(Int, String)] = [(350, "0.35 ms: may click"), (400, "0.4 ms: may click"), (500, "0.5 ms: may click"), (750, "0.75 ms: may click"), (1_000, "1 ms: may click"),
                                           (1_500, "1.5 ms: may click"), (2_000, "2 ms: may click"),
                                           (3_000, "3 ms: may click"), (5_000, "5 ms: may click"), (6_000, "6 ms: may click"),
                                           (10_000, "10 ms: real-time kernel"), (12_000, "12 ms"), (20_000, "20 ms"),
                                           (24_000, "24 ms"), (30_000, "30 ms: quiet wired"), (48_000, "48 ms"),
                                           (50_000, "50 ms: default"), (96_000, "96 ms"), (100_000, "100 ms: busy network"), (150_000, "150 ms"),
                                           (200_000, "200 ms: Wi-Fi"), (300_000, "300 ms: weak Wi-Fi"), (500_000, "500 ms: most robust")]
    var bufferUs: Int { Int(((n("buffer_ms") ?? 50) * 1000).rounded()) }
    var cycleUs: Int { p.status["cycle_setting_us"] as? Int ?? 500 }
    func setDefault(_ i: Int) {
        guard Self.defaults.indices.contains(i) else { return }   // "Your own" changes nothing: the two pickers below do
        let d = Self.defaults[i]
        wantCycle = (d.1, d.2, ProcessInfo.processInfo.systemUptime + 5)
        if bufferUs != d.1 { p.run(String(format: "rx buffer %g", Double(d.1) / 1000)) } else { finishDefault(bufferUs, cycleUs) }
    }
    func finishDefault(_ buffer: Int, _ cycle: Int) {
        guard let w = wantCycle else { return }
        if ProcessInfo.processInfo.systemUptime > w.until { wantCycle = nil; return }
        guard buffer == w.buffer else { return }
        wantCycle = nil
        if cycle != w.cycle { p.run("cycle \(w.cycle)") }
    }
    var bufferRows: [(Int, String)] {
        let min = Swift.max(Int(((n("buffer_min_ms") ?? 10) * 1000).rounded()), 2 * (p.status["cycle_setting_us"] as? Int ?? 500))
        let rows = Self.buffers.filter { $0.0 >= min || $0.0 == bufferUs }
        return rows.contains { $0.0 == bufferUs } ? rows : (rows + [(bufferUs, String(format: "%g ms", Double(bufferUs) / 1000))]).sorted { $0.0 < $1.0 }
    }
    /// Frames in that time, to the nearest one (eta-tui's `samples`).
    nonisolated static func samples(_ us: Int, _ rate: Int) -> Int { (us * rate + 500_000) / 1_000_000 }
    /// The rate the sizes are counted at: what plays, or what the sender is set to while nothing does. None for a DSD file: its bits aren't samples of that kind.
    var rate: Int? {
        if ((p.status["player"] as? [String: Any])?["dsd_rate"] as? Int ?? 0) > 0 { return nil }
        return (p.status["rate"] as? Int).flatMap { $0 > 0 ? $0 : nil }
    }
    func size(_ us: Int, _ name: String) -> String { rate.map { "\(name)  (\(Self.samples(us, $0)) samples)" } ?? name }

    func s(_ k: String) -> String { p.status[k].map { "\($0)" } ?? "—" }
    func n(_ k: String) -> Double? { p.status[k] as? Double ?? (p.status[k] as? Int).map(Double.init) }
    var rx: [String: Any] { p.status["rx"] as? [String: Any] ?? [:] }

    var verdict: (String, Color) {
        if p.status["ok"] as? Bool == false { return (p.status["error"] as? String ?? "etad isn't answering", .red) }
        if p.status["sender_mode"] as? String == "standby" { return ("Standby: nothing is sent", .secondary) }
        let problems = ["gaps", "underruns"].compactMap { rx[$0] as? Int }.reduce(0, +)
        switch s("state") {
        case "STREAMING" where rx["output_running"] as? Bool == true:
            return problems == 0 ? ("Playing, no dropouts", .green) : ("Playing, \(problems) glitch(es) this stream", .orange)
        case "STREAMING": return ("Starting: the receiver is filling its buffer", .orange)
        case "READY": return ("Connected, nothing playing", .green)
        case "PROBING", "OPENING": return ("Opening a stream", .orange)
        case "CLOSING": return ("Stopping", .orange)
        case "DISCOVERING": return ("Looking for the receiver", .orange)
        case "FAULT": return ("Lost the receiver; retrying", .red)
        default: return (s("state"), .secondary)
        }
    }

    /// Revision 1.9: the group's members (status "group"), null for one receiver.
    var members: [[String: Any]] { p.status["group"] as? [[String: Any]] ?? [] }
    /// A selector for `group`: the DEVICE_ID, or the name for a receiver known only by MAC.
    static func sel(_ id: String, _ name: String) -> String { id.contains(":") ? name : id }
    /// The receivers playing together, in order (the first leads the clock): the group's, else the paired one.
    var chosen: [(key: String, sel: String)] {
        if !members.isEmpty {
            return members.map { m in let s = m["select"] as? String ?? ""; return (m["id"] as? String ?? s, s) }
        }
        guard let pd = p.peers["paired"] as? [String: Any], let id = pd["id"] as? String else { return [] }
        return [(id, Self.sel(id, pd["name"] as? String ?? ""))]
    }
    /// Receivers to choose from: the members, then every receiver heard (by DEVICE_ID, else MAC).
    var candidates: [(id: String, name: String)] {
        let seen = p.peers["seen"] as? [[String: Any]] ?? [], ingroup = p.peers["group"] as? [[String: Any]] ?? []
        // Typed steps: as one expression, Swift on the Intel CI runner gave up type-checking it.
        let heard: [[String: Any]] = ingroup + seen.filter { $0["status"] as? String != "discovered" }
        var all: [(id: String, name: String)] = members.map { d -> (id: String, name: String) in
            (d["id"] as? String ?? d["select"] as? String ?? "", d["name"] as? String ?? "")
        }
        all += heard.map { d -> (id: String, name: String) in (d["id"] as? String ?? "", d["name"] as? String ?? "") }
        var rows: [(id: String, name: String)] = []
        for r in all where !r.id.isEmpty && !rows.contains(where: { $0.id == r.id }) { rows.append(r) }
        return rows
    }

    typealias Rx = (id: String, name: String)

    /// The receivers to list: candidates, then ones only discovered (they get Pair).
    var receiverRows: [Rx] {
        let seen: [[String: Any]] = p.peers["seen"] as? [[String: Any]] ?? []
        var rows: [Rx] = candidates
        for d in seen {
            let id: String = d["id"] as? String ?? ""
            if id.isEmpty || rows.contains(where: { $0.id == id }) { continue }
            rows.append((id, d["name"] as? String ?? ""))
        }
        return rows
    }

    /// A receiver's status from peers: paired, available, refused, discovered ("paired" for group members).
    func receiverStatus(_ id: String) -> String {
        let seen: [[String: Any]] = p.peers["seen"] as? [[String: Any]] ?? []
        if let d = seen.first(where: { $0["id"] as? String == id }), let st = d["status"] as? String { return st }
        let ingroup: [[String: Any]] = p.peers["group"] as? [[String: Any]] ?? []
        if member(id) != nil || ingroup.contains(where: { $0["id"] as? String == id }) { return "paired" }
        return ""
    }

    func member(_ id: String) -> [String: Any]? {
        members.first { m in (m["id"] as? String ?? m["select"] as? String) == id }
    }

    /// Under the name: the DAC, the status unless paired, and while several play the role, sync and slips.
    func receiverCaption(_ id: String, _ st: String) -> String {
        let seen: [[String: Any]] = p.peers["seen"] as? [[String: Any]] ?? []
        let d: [String: Any]? = seen.first { $0["id"] as? String == id }
        let m: [String: Any] = member(id) ?? [:]
        var parts: [String] = []
        parts.append(d?["detail"] as? String ?? m["dac"] as? String ?? "")
        parts.append(st == "paired" ? "" : st == "refused" ? "paired to another sender" : st)
        if chosen.count > 1 {
            parts.append(m["role"] as? String ?? "")
            let err: Double? = m["sync_error_us"] as? Double ?? (m["sync_error_us"] as? Int).map { Double($0) }
            if let e = err { parts.append(String(format: "sync %+.0f µs", e)) }
            if let n = m["slips"] as? Int { parts.append("\(n) slips") }
        }
        parts.append(m["last_error"] as? String ?? (members.isEmpty && s("state") == "FAULT" && chosen.first?.key == id ? "not answering" : ""))
        return parts.filter { !$0.isEmpty }.joined(separator: " · ")
    }

    /// The toggle plays to this receiver too; off leaves it out (one stays on).
    func setReceiver(_ r: Rx, _ v: Bool) {
        let list: [String] = v ? chosen.map(\.sel) + [Self.sel(r.id, r.name)] : chosen.filter { $0.key != r.id }.map(\.sel)
        p.run(list.isEmpty ? "group" : "group " + list.joined(separator: ","))
    }

    @ViewBuilder func receiverRow(_ r: Rx, paired pairedId: String?) -> some View {
        let st: String = receiverStatus(r.id)
        let caption: String = receiverCaption(r.id, st)
        let on: Bool = chosen.contains { $0.key == r.id }
        let label = VStack(alignment: .leading) {
            Text(r.name.isEmpty ? r.id : r.name)
            if !caption.isEmpty { Text(caption).font(.caption).foregroundStyle(.secondary).monospacedDigit() }
        }
        Group {
            if st == "discovered" || st == "refused" {
                HStack { label; Spacer(); Button("Pair") { p.run("pair " + r.id) }.disabled(st == "refused") }
            } else {
                Toggle(isOn: Binding(get: { on }, set: { setReceiver(r, $0) })) { label }
                    .disabled(on && chosen.count == 1)   // keep one receiver playing
            }
        }
        .contextMenu { if r.id == pairedId { Button("Unpair…") { confirmUnpair = true } } }
    }

    /// One list of receivers (SPEC 11.4): the toggle beside each name plays to it; turn on more to play
    /// to them together (multi-receiver, beta), the first turned on leading the clock. Right-click the paired one to unpair.
    /// ponytail: split into small typed pieces; CI's older Swift timed out type-checking it as one body.
    @ViewBuilder var receiversSection: some View {
        let pairedId: String? = (p.peers["paired"] as? [String: Any])?["id"] as? String
        let shownName: String? = p.status["receiver"] as? String
        let rows: [Rx] = receiverRows
        Section("Receivers") {
            ForEach(rows, id: \.id) { r in
                receiverRow(r, paired: pairedId)
                if r.id == pairedId || r.name == shownName { outputs.padding(.leading, 16); underReceiver }
            }
            if rows.isEmpty { Text("No receivers heard in the last minute").foregroundStyle(.secondary) }
            else if rows.count < 2 {
                Text("Turn on more receivers to play to them together (beta); others show here once heard")
                    .font(.caption).foregroundStyle(.secondary)
            }
            Toggle(isOn: Binding(get: { p.status["auto_switch"] as? Bool ?? true }, set: { p.run("autoswitch \($0 ? "on" : "off")") })) {
                Text("Move to another receiver by itself")
                Text("When yours is gone. Mind the volume: the other amp may be louder.").font(.caption).foregroundStyle(.secondary)
            }
        }
    }

    /// The paired receiver's outputs (revision 1.10), under its name: the ones playing, leader first,
    /// then the rest folded away. Turn on several to play them in sync; the first on leads the clock.
    @ViewBuilder var outputs: some View {
        // Lyte OS and βETA OS send their counts as a line of this list too (eta rx output shows it): nothing to play on
        let outs = (p.status["rx_outputs"] as? [[String: Any]] ?? []).filter { !($0["name"] as? String ?? "").hasPrefix("interrupts/s") }
        let inUse = outs.filter { $0["leader"] as? Bool == true } + outs.filter { $0["current"] as? Bool == true && $0["leader"] as? Bool != true }
        let ids = inUse.compactMap { $0["id"] as? String }
        let unused = outs.filter { !ids.contains($0["id"] as? String ?? "") }
        ForEach(inUse.indices, id: \.self) { i in dacToggle(inUse[i], ids) }
        if !unused.isEmpty {
            DisclosureGroup("Other outputs (\(unused.count))", isExpanded: $otherDacs) {
                ForEach(unused.indices, id: \.self) { i in dacToggle(unused[i], ids) }
            }
        }
    }

    /// One receiver output: on plays it too, in sync; the first on leads the clock (revision 1.10).
    func dacToggle(_ o: [String: Any], _ ids: [String]) -> some View {
        let id = o["id"] as? String ?? "", on = ids.contains(id)
        return Toggle(isOn: Binding(get: { on }, set: { v in
            let next = v ? ids + [id] : ids.filter { $0 != id }
            if !next.isEmpty && next.count <= 4 { p.run("rx output " + next.joined(separator: " ")) }
        })) {
            Text((o["name"] as? String ?? "?") + (ids.count > 1 && ids.first == id ? " (leads)" : ""))
        }.disabled(on && ids.count == 1)   // keep one playing
    }

    var body: some View {
        let paired = p.status["paired"] as? Bool == true
        let target = n("buffer_ms") ?? 50
        Form {
            let waiting = p.status["rx_waiting"] as? [[String: Any]] ?? []
            if paired && !waiting.isEmpty {   // revision 1.8: other computers asking the receiver to pair
                Section("Waiting to pair with \(s("receiver"))") {
                    ForEach(waiting.indices, id: \.self) { i in
                        let w = waiting[i], id = w["id"] as? String ?? ""
                        HStack {
                            Text((w["name"] as? String).flatMap { $0.isEmpty ? nil : $0 } ?? id)
                            Spacer()
                            Button("Allow") { p.run("rx pair \(id)") }
                        }
                    }
                }
            }
            Section("Receiver") {
                Label(verdict.0, systemImage: "circle.fill").foregroundStyle(verdict.1)
                if let e = p.status["last_error"] as? String, !e.isEmpty { Text(e).foregroundStyle(.red).font(.caption) }
                if let old = p.status["switched_from"] as? String { Text("Switched to \(s("receiver")): \(old) is gone").foregroundStyle(.orange).font(.caption) }
                if let t = p.status["notice"] as? String { Text(t).foregroundStyle(.orange).font(.caption) }
                LabeledContent("Receiver", value: paired ? s("receiver") : "not paired")
                LabeledContent("DAC", value: s("dac"))
                LabeledContent("Network", value: s("interface"))
                LabeledContent("Buffer") {
                    Text(n("level_ms").map { String(format: "%.1f / %g ms", $0, target) } ?? "—").monospacedDigit()
                }
                ProgressView(value: min(n("level_ms") ?? 0, target * 2), total: target * 2)
                LabeledContent("Clock") { Text(n("ppm").map { String(format: "%+.1f ppm vs the DAC", $0) } ?? "—").monospacedDigit() }
                LabeledContent("Glitches", value: "gaps \(rx["gaps"] ?? 0) · underruns \(rx["underruns"] ?? 0) · late \(p.status["late_cycles"] ?? 0)")
                Picker("Sender", selection: Binding(get: { p.status["sender_mode"] as? String ?? "normal" }, set: { p.run("sender \($0)") })) {
                    Text("Priority").tag("priority")
                    Text("Normal").tag("normal")
                    Text("Standby").tag("standby")
                }.pickerStyle(.segmented)
                Text("Priority: always ready, starts instantly, uses more CPU. Normal: idles when silent. Standby: sends nothing, frees the receiver.")
                    .font(.caption).foregroundStyle(.secondary)
            }
            Section("Settings") {
                Picker("Defaults", selection: Binding(get: { Self.defaults.firstIndex { $0.1 == bufferUs && $0.2 == cycleUs } ?? -1 }, set: { setDefault($0) })) {
                    ForEach(Self.defaults.indices, id: \.self) { Text(Self.defaults[$0].0).tag($0) }
                    Text("Your own: pick below").tag(-1)
                }.disabled(!paired)
                Picker("Send cycle", selection: Binding(get: { p.status["cycle_setting_us"] as? Int ?? 500 }, set: { wantCycle = nil; p.run("cycle \($0)") })) {
                    ForEach(Self.cycles, id: \.0) { Text(size($0.0, $0.1)).tag($0.0) }
                }
                Picker("Receiver buffer", selection: Binding(get: { bufferUs }, set: { wantCycle = nil; p.run(String(format: "rx buffer %g", Double($0) / 1000)) })) {
                    ForEach(bufferRows, id: \.0) { Text(size($0.0, $0.1)).tag($0.0) }
                }.disabled(!paired)
                BufferView(us: bufferUs, cycle: p.status["cycle_setting_us"] as? Int ?? 500,
                           min: Int(((n("buffer_min_ms") ?? 10) * 1000).rounded()), rate: rate, track: track).opacity(paired ? 1 : 0.4)
                if paired, (n("buffer_min_ms") ?? 10) >= 1 {
                    Text(String(format: "This receiver's smallest buffer is %g ms. Smaller ones, down to 0.35 ms, need a receiver in fast mode.", n("buffer_min_ms") ?? 10))
                        .font(.caption).foregroundStyle(.secondary)
                }
                Picker("DSD", selection: Binding(get: { p.status["dsd"] as? String ?? "auto" }, set: { p.run("dsd \($0)") })) {
                    Text("Auto: native if the DAC takes it").tag("auto")
                    Text("Native DSD").tag("native")
                    Text("DoP (DSD over PCM)").tag("dop")
                }
                let ifs = p.interfaces["interfaces"] as? [[String: Any]] ?? []
                Picker("Network path", selection: Binding(get: { p.interfaces["mode"] as? String ?? "auto" }, set: { p.run("interface \($0)") })) {
                    Text("Automatic (cable first)").tag("auto")
                    ForEach(ifs.indices, id: \.self) { i in
                        let f = ifs[i], name = f["name"] as? String ?? "?"
                        Text("\(f["label"] as? String ?? name) (\(name))\(f["link"] as? Bool == true ? "" : ", no link")").tag(name)
                    }
                }
            }
            receiversSection
        }
        .formStyle(.grouped)
        .onReceive(p.$status) { st in
            let ms = st["buffer_ms"] as? Double ?? Double(st["buffer_ms"] as? Int ?? 50)   // from `st`: p.status is still the one before
            finishDefault(Int((ms * 1000).rounded()), st["cycle_setting_us"] as? Int ?? 500)
            let rx = st["rx"] as? [String: Any] ?? [:]
            track.update(key: "\(st["peer_id"] ?? "") \(st["buffer_ms"] ?? "") \(st["cycle_setting_us"] ?? "")",
                         playing: st["state"] as? String == "STREAMING" && rx["output_running"] as? Bool == true,
                         count: ["gaps", "underruns"].compactMap { rx[$0] as? Int }.reduce(0, +), now: ProcessInfo.processInfo.systemUptime)
        }
        .confirmationDialog("Unpair this Mac from the receiver?", isPresented: $confirmUnpair) {
            Button("Unpair", role: .destructive) { p.run("unpair") }
        } message: { Text("Pair again from the list here once the receiver shows as available.") }
    }
}

/// How a buffer and a send cycle play: 0 clear, 1 rare gaps, 2 gaps, 3 broken (the same in eta-tui and windows/buffer_fit.h).
/// Before there is anything to count it is a forecast: gaps plus times run dry in 20 s, measured on one Raspberry Pi 4 in fast
/// mode with one USB DAC over a cable, the worst run. After 20 s of music the receiver's own count decides.
struct PlayTrack {
    static let cycles = [125, 250, 500, 1000, 2000, 4000]
    static let measured: [(Int, [Int])] = [
        (500, [3, 3, 3, 3, 3, 3]),
        (1_000, [2, 2, 2, 3, 3, 3]),
        (2_000, [1, 2, 3, 3, 3, 3]),
        (3_000, [1, 1, 0, 1, 3, 3]),
        (5_000, [2, 0, 0, 1, 3, 3]),
        (10_000, [1, 0, 0, 1, 1, 0]),
        (14_000, [0, 0, 1, 1, 1, 0]),
        (20_000, [0, 0, 0, 1, 1, 0]),
        (50_000, [0, 0, 0, 0, 0, 0])
    ]
    static func forecast(_ us: Int, _ cycle: Int) -> Int {   // sizes between two measured ones play like the smaller
        guard us >= 2 * cycle, let row = measured.last(where: { $0.0 <= us }), let c = cycles.lastIndex(where: { $0 <= cycle }) else { return 3 }
        return row.1[c]
    }
    static func band(_ n: Int) -> Int { n == 0 ? 0 : n < 10 ? 1 : n < 100 ? 2 : 3 }

    private var key = "", since = 0.0, base: Int?, last: Int?, cur = 0

    /// Every status: `count` is the stream's gaps and dry moments so far. The first 3 s, the start, don't count.
    mutating func update(key k: String, playing: Bool, count: Int, now: Double) {
        if k != key { key = k; last = nil; base = nil; since = now; cur = 0 }
        if !playing || count < base ?? 0 { base = nil; since = now; cur = 0; return }
        guard let b = base else { if now - since >= 3 { base = count; since = now }; return }
        cur = Self.band(count - b)
        if now - since >= 20 { last = cur; cur = 0; base = count; since = now }
    }
    func level(_ us: Int, _ cycle: Int) -> Int { us < 2 * cycle ? 3 : max(last ?? Self.forecast(us, cycle), cur) }
}

/// The receiver's buffer as a row of sends, with its samples below (eta-tui's `buffer_view`), in the colour of how it plays.
struct BufferView: View {
    let us: Int, cycle: Int, min: Int, rate: Int?, track: PlayTrack
    static let colors: [Color] = [.green.opacity(0.65), Color(red: 0.984, green: 0.702, blue: 0.082),   // #fbb315
                                  Color(red: 0.945, green: 0.541, blue: 0.349), Color(red: 0.863, green: 0.235, blue: 0.239)]   // #f18a59, #dc3c3d

    static func ms(_ us: Int) -> String { String(format: "%g", Double(us) / 1000) }
    var even: Bool { us % cycle == 0 }
    var small: Bool { us < 2 * cycle }
    /// Sends per block: as few as make 40 blocks or less, and whole blocks when the sends fit evenly.
    var sends: Int { (1...max(1, us / cycle)).first { (us + cycle * $0 - 1) / (cycle * $0) <= 40 && (!even || us / cycle % $0 == 0) } ?? 1 }
    /// The next size that holds whole sends; whole ms from 10 up.
    func near(_ up: Bool) -> Int? {
        let ok = { (b: Int) in b % cycle == 0 && b >= min && b >= 2 * cycle && (b < 10_000 || b % 1000 == 0) }
        return up ? stride(from: us / 125 * 125 + 125, through: 500_000, by: 125).first(where: ok)
                  : stride(from: (us - 1) / 125 * 125, through: 125, by: -125).first(where: ok)
    }
    var verdict: (String, String, Color) {
        if small { return ("xmark.octagon.fill", "Too small: it must hold two sends, \(Self.ms(2 * cycle)) ms or more. Or pick a shorter send cycle.", .red) }
        if even { return ("checkmark.circle.fill", "Even: \(us / cycle) sends fit.", .green) }
        let fits = [near(false), near(true)].compactMap { $0 }.map(Self.ms).joined(separator: " or ")
        return ("exclamationmark.triangle.fill", String(format: "Uneven: %.1f sends, so the last one is cut. It still plays; ", Double(us) / Double(cycle)) + "\(fits) ms fits evenly.", .orange)
    }

    var body: some View {
        let block = cycle * sends, v = verdict, level = track.level(us, cycle)
        VStack(alignment: .leading, spacing: 6) {
            Text("Each block is \(sends == 1 ? "one send" : "\(sends) sends"): " + (rate.map { "\(EtaPanel.samples(block, $0)) samples at \(Self.ms($0)) kHz" } ?? "\(Self.ms(block)) ms")).font(.caption).foregroundStyle(.secondary)
            Canvas { g, size in
                let w = size.width * CGFloat(block) / CGFloat(us)
                for i in 0..<((us + block - 1) / block) {
                    let x = CGFloat(i) * w
                    let r = CGRect(x: x, y: 0, width: Swift.max(1, Swift.min(w, size.width - x) - 1.5), height: size.height)
                    g.fill(Path(roundedRect: r, cornerRadius: 2), with: .color(Self.colors[level]))
                }
            }.frame(height: 26)
                .accessibilityElement().accessibilityLabel(["Plays clear", "Rare gaps", "Gaps", "Doesn't play"][level])
            if let rate {
                HStack(spacing: 0) {
                    Text("Samples").frame(maxWidth: .infinity, alignment: .leading)
                    ForEach(1..<5) { q in Text("\((us * rate * q + 2_000_000) / 4_000_000)").frame(maxWidth: .infinity, alignment: .trailing) }
                }.font(.caption2.monospacedDigit()).foregroundStyle(.secondary)
            }
            Label { Text(v.1) } icon: { Image(systemName: v.0).foregroundStyle(v.2) }.font(.caption)
        }
        .accessibilityElement(children: .combine)
    }
}
