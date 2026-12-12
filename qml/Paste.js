function needsConfirmation(text) {
    return /[\x00-\x1f\x7f-\x9f\u2028\u2029]/.test(text)
}
