import simd

/// Decides when the pointer and the cat are out of sight: when a Mac would hide its own pointer, and at no other time.
///
/// There are three such moments. Someone types, and the pointer would be in the way of the words. A film fills the screen. Or the app in front has asked for no pointer at all.
public struct Presence {
    /// The mark is visible immediately. The cat takes a little longer.
    public static let fadeIn: Double = 0.22
    /// The pointer comes back after moving this far, in points. A desk that shakes while someone types moves it less.
    public static let nudge: Float = 3
    /// A film may hide the pointer after this many seconds without the mouse.
    public static let patience: Double = 3

    /// Whether typing hides them.
    public var hidesWhileTyping = true {
        didSet { if !hidesWhileTyping { isTyping = false } }
    }
    /// The app in front shows an empty pointer.
    public var isBlank = false
    /// The app in front fills the screen and keeps it awake.
    public var isWatching = false

    private var isTyping = false
    private var appearedAt: Double?
    private var lastUse = -Double.infinity
    private var at: Vec2

    public init(at p: Vec2, time: Double) { at = p; lastUse = time }

    public func isHidden(at time: Double) -> Bool { isBlank || (isTyping && hidesWhileTyping) || (isWatching && time - lastUse > Presence.patience) }

    /// Seconds since the mouse was last used.
    public func rest(at time: Double) -> Double { time - lastUse }

    /// - Parameter isShortcut: whether Command or Control was held. Copying something is not typing.
    public mutating func pressedKey(at time: Double, isShortcut: Bool) {
        guard hidesWhileTyping, !isShortcut else { return }
        isTyping = true
        appearedAt = nil
    }

    /// Sample once per frame, including while hidden. A fresh key cancels any pending fade.
    public mutating func catOpacity(at time: Double, reduceMotion: Bool = false) -> Float {
        if isHidden(at: time) {
            appearedAt = nil
            return 0
        }
        let start = appearedAt ?? time
        appearedAt = start
        return reduceMotion ? 1 : ease(Float((time - start) / Presence.fadeIn))
    }

    /// Call once per frame with the pointer's position.
    public mutating func moved(to p: Vec2, at time: Double) {
        if simd_distance(p, at) > Presence.nudge { usedMouse(at: time); at = p }
    }

    /// Clicking and scrolling bring them back, too. Everything else that happens has nothing to do with the mouse.
    public mutating func usedMouse(for event: Cat.Event, at time: Double) {
        switch event {
        case .press, .release, .scroll: usedMouse(at: time)
        default: break
        }
    }

    public mutating func usedMouse(at time: Double) {
        isTyping = false
        lastUse = time
    }
}
