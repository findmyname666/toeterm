function needsConfirmation(text) {
    return /[\x00-\x1f\x7f-\x9f\u2028\u2029]/.test(text)
}

function preview(text) {
    return JSON.stringify(text).replace(/[\x7f-\x9f\u2028\u2029]/g, function(ch) {
        return "\\u" + ("0000" + ch.charCodeAt(0).toString(16)).slice(-4)
    })
}
