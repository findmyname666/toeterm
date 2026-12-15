// The caller supplies the single-tap timer so dragging and keyboard touches
// can cancel a pending keyboard toggle before it fires.
function Sequence() {
    this.tracking = false;
    this.second = false;
    this.startX = 0;
    this.startY = 0;
    this.startTime = 0;
    this.lastX = 0;
    this.lastY = 0;
}

function near(x, y, x0, y0, distance) {
    var dx = x - x0;
    var dy = y - y0;
    return dx * dx + dy * dy <= distance * distance;
}

Sequence.prototype.press = function(eligible, x, y, now, distance, timer) {
    this.tracking = eligible;
    this.second = eligible && timer.running && near(x, y, this.lastX, this.lastY, distance);
    var finishPrevious = eligible && timer.running && !this.second;
    timer.stop();
    this.startX = x;
    this.startY = y;
    this.startTime = now;
    return finishPrevious;
};

Sequence.prototype.move = function(eligible, x, y, distance) {
    if (!eligible || !near(x, y, this.startX, this.startY, distance))
        this.tracking = false;
};

Sequence.prototype.release = function(now, x, y, timer) {
    if (!this.tracking)
        return "drag";
    this.tracking = false;
    if (now - this.startTime > timer.interval)
        return "single";
    if (this.second)
        return "double";
    this.lastX = x;
    this.lastY = y;
    timer.restart();
    return "pending";
};

Sequence.prototype.cancel = function(timer) {
    this.tracking = false;
    this.second = false;
    timer.stop();
};
