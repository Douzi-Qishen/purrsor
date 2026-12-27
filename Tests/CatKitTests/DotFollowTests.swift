import simd
import Testing
@testable import CatKit

@Suite struct DotFollowing {
    private let start = Vec2(500, 500)

    @Test(arguments: [Float(60), 120]) func trailsThenCatchesUp(rate: Float) {
        var normal = Walkthrough(rate: rate)
        var trailing = normal
        trailing.cat.dotMode = .always
        trailing.cat.jump(to: start)
        let stop = normal.flick(600, toward: 180)
        _ = trailing.flick(600, toward: 180)
        normal.wait(0.15, at: stop)
        trailing.wait(0.15, at: stop)
        let behind = trailing.cat.gap(to: stop)
        #expect(behind > normal.cat.gap(to: stop) + 50)
        #expect(trailing.cat.chase.lunge == nil)
        trailing.wait(2.5, at: stop)
        #expect((29...37).contains(trailing.cat.gap(to: stop)))
        #expect(trailing.cat.isResting)
        trailing.cat.dotMode = .never
        trailing.wait(2, at: stop)
        #expect(abs(trailing.cat.gap(to: stop) - Cat.gap) < 3)
        #expect(trailing.cat.markOpacity == 0)
    }

    @Test func automaticDotGoesAwayWhenCaught() {
        var w = Walkthrough()
        w.cat.dotMode = .automatic
        #expect(w.cat.markOpacity == 0)
        let stop = w.flick(600, toward: 180)
        #expect(w.cat.markOpacity > 0.5)
        w.wait(2.9, at: stop)
        #expect(w.cat.markOpacity < 0.01)
        #expect(abs(w.cat.gap(to: stop) - Cat.gap) < 3)
    }

    @Test(arguments: [Float(0.5), 1, 2]) func leavesRoomAtTheEdge(size: Float) {
        var w = Walkthrough()
        w.cat.size = size
        w.cat.feel.chase = 2
        w.cat.dotMode = .always
        let yard = (min: Vec2.zero, max: Vec2(1400, 900))
        w.cat.yard = yard
        for p in [start, Vec2(1399, 150), Vec2(1, 1), Vec2(1399, 899)] {
            w.cat.jump(to: p)
            w.wait(1.5, at: p)
            #expect(w.cat.gap(to: p) > 30 * size.squareRoot())
            // Chase.Situation.inside leaves the bottom 0.05 cat units for the soles.
            #expect(w.cat.sticksOut(of: yard) < 0.05 * w.cat.scale + 0.1)
        }
    }

    @Test func dragUsesRealPointerEvenDuringChase() {
        var w = Walkthrough()
        w.cat.dotMode = .always
        let p = w.flick(440, toward: 0)
        w.cat.handle(.press(.left))
        #expect(w.cat.clip == .left)
        w.cat.step(1 / 60, pointer: p + Vec2(14, 0))
        #expect(w.cat.isHolding)
        w.cat.handle(.release)
        w.cat.step(1 / 60, pointer: p)
        #expect(!w.cat.isHolding)
    }

    @Test func clickingDoesNotPullTheCatAcrossTheScreen() {
        var w = Walkthrough()
        w.cat.dotMode = .always
        w.cat.feel.chase = 2
        let p = w.flick(680, toward: 180)
        var runner = w
        w.cat.handle(.press(.left))
        w.cat.handle(.release)
        w.wait(0.12, at: p)
        runner.wait(0.12, at: p)
        #expect(w.cat.clip == .left)
        #expect(simd_distance(w.cat.position, runner.cat.position) < 0.4 * w.cat.scale)
        w.wait(2.7, at: p)
        #expect(abs(w.cat.gap(to: p) - 42) < 3)
    }
}
