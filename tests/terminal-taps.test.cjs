const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');
const test = require('node:test');

const taps = vm.createContext({});
vm.runInContext(fs.readFileSync(path.join(__dirname, '../qml/TerminalTaps.js'), 'utf8'), taps);

function setup() {
    const sequence = new taps.Sequence();
    const timer = {
        running: false, interval: 350,
        restart() { this.running = true; },
        stop() { this.running = false; }
    };
    return {
        sequence, timer,
        press: (x, time) => sequence.press(true, x, 20, time, 16, timer),
        release: (x, time) => sequence.release(time, x, 20, timer)
    };
}

test('single tap defers the toggle and a nearby second tap consumes it', () => {
    const { timer, press, release } = setup();
    assert.equal(press(22, 0), false);
    assert.equal(release(22, 30), 'pending');
    assert.equal(timer.running, true);
    assert.equal(press(24, 140), false);
    assert.equal(timer.running, false);
    assert.equal(release(24, 170), 'double');
    assert.equal(timer.running, false);
});

test('separate locations complete the first tap and start another', () => {
    const { timer, press, release } = setup();
    press(20, 0);
    release(20, 30);
    assert.equal(press(120, 110), true);
    assert.equal(release(120, 140), 'pending');
    assert.equal(timer.running, true);
});

test('crossing the drag threshold and returning cannot become a tap', () => {
    const { sequence, timer, press, release } = setup();
    press(20, 0);
    sequence.move(true, 60, 20, 16);
    sequence.move(true, 20, 20, 16);
    assert.equal(release(20, 70), 'drag');
    assert.equal(timer.running, false);
});

test('cancel drops pending and active taps', () => {
    const { sequence, timer, press, release } = setup();
    press(20, 0);
    release(20, 30);
    sequence.cancel(timer);
    assert.equal(timer.running, false);
    press(20, 80);
    sequence.cancel(timer);
    assert.equal(release(20, 110), 'drag');
    assert.equal(timer.running, false);
});
