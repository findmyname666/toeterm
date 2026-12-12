function needsConfirmation(text) {
    return /[\x00-\x1f\x7f-\x9f\u2028\u2029]/.test(text)
}

function preview(text) {
    var limit = 2048
    var shortened = text.length > limit
    var end = limit
    var last = text.charCodeAt(end - 1)
    if (shortened && last >= 0xd800 && last <= 0xdbff)
        --end
    var escaped = JSON.stringify(text.slice(0, end)).replace(/[\x7f-\x9f\u2028\u2029]/g, function(ch) {
        return "\\u" + ("0000" + ch.charCodeAt(0).toString(16)).slice(-4)
    })
    return shortened ? escaped + "…" : escaped
}
