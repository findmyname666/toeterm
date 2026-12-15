#include "ptyiface.h"
#include "terminal.h"

#include "textrender.h"
#include "util.h"

#include <QClipboard>
#include <QGuiApplication>
#include <QElapsedTimer>
#include <QTimer>
#include <cerrno>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>

static void check(bool passed, const char *description)
{
    if (!passed)
        qFatal("Failed: %s", description);
}

static void checkClipboard()
{
    Terminal words;
    words.setTermSize(QSize(16, 2));
    words.insertInBuffer("a ~/.ssh/config\r\nnext");
    QTemporaryDir config;
    QSettings settings(QDir(config.path()).filePath("test.ini"), QSettings::IniFormat);
    Util selectionUtil(&settings);
    selectionUtil.setTerm(&words);
    settings.setValue("ui/dragMode", "select");
    settings.setValue("ui/fontSize", 12);
    TextRender renderer;
    renderer.setUtil(&selectionUtil);
    renderer.setTerminal(&words);
    selectionUtil.setRenderer(&renderer);
    QClipboard *clipboard = QGuiApplication::clipboard();
    clipboard->setText("keep");
    selectionUtil.selectToken(QPoint(9, 1));
    check(clipboard->text() == "keep", "automatic copy defaults off");
    settings.setValue("ui/copyOnSelection", true);
    selectionUtil.selectToken(QPoint(9, 1));
    check(clipboard->text() == "~/.ssh/config", "automatic copy uses the selected token");
    selectionUtil.mousePress(10, 10);
    selectionUtil.setAllowGestures(true);
    selectionUtil.mouseRelease(50, 20);
    check(clipboard->text() == "~/.ssh/config", "waking gesture handling cannot copy a stale drag");
    const int rowY = renderer.fontHeight() * 2 - renderer.fontDescent();
    selectionUtil.mousePress(renderer.fontWidth() * 8, rowY);
    selectionUtil.mouseRelease(renderer.fontWidth() * 12, rowY);
    check(clipboard->text() == "~/.ssh/config", "an empty drag preserves the clipboard");
    selectionUtil.mousePress(renderer.fontWidth() - 2, rowY);
    selectionUtil.mouseRelease(renderer.fontWidth() * 3 - 2, rowY);
    check(clipboard->text() == "nex", "a completed drag copies its selected range");
}

int main(int argc, char **argv)
{
    if (argc == 2 && QByteArray(argv[1]) == "--clipboard") {
        QGuiApplication app(argc, argv);
        checkClipboard();
        return 0;
    }

    QCoreApplication app(argc, argv);
    Terminal term;
    term.setTermSize(QSize(8, 3));
    term.insertInBuffer("abcdef\r\033[2C\033[2P");
    check(term.currentLine().at(2).c == 'e', "delete shifts remaining columns");
    term.insertInBuffer("\033[2@");
    check(term.currentLine().at(4).c == 'e', "insert shifts columns right");
    term.insertInBuffer("\033[12X");
    check(term.cursorPos() == QPoint(3, 1), "erase stays on the current line");
    term.insertInBuffer("\033[12S");
    check(term.backBuffer().size() == 3, "scroll count is bounded by the region");

    Terminal lineEditor;
    lineEditor.setTermSize(QSize(8, 3));
    lineEditor.insertInBuffer("history\033[S\033[3;1Hbottom\r\033[L");
    check(lineEditor.currentLine().isEmpty(), "insert a blank line at the bottom margin");
    check(lineEditor.backBuffer().size() == 1, "line insertion preserves scrollback");
    lineEditor.insertInBuffer("bottom\r\033[M");
    check(lineEditor.currentLine().isEmpty(), "delete a line at the bottom margin");
    check(lineEditor.backBuffer().size() == 1, "line deletion preserves scrollback");

    Terminal words;
    words.setTermSize(QSize(16, 2));
    words.insertInBuffer("a ~/.ssh/config\r\nnext\r\nlast");
    words.scrollBackBufferBack(1);
    check(words.selectToken(QPoint(9, 1)) && words.selection() == QRect(3, 1, 13, 1),
          "select a path in visible scrollback");
    check(words.selectedText() == "~/.ssh/config", "copy the selected path");
    check(words.selectToken(QPoint(2, 2)) && words.selection() == QRect(1, 2, 4, 1),
          "select a token below visible scrollback");
    check(!words.selectToken(QPoint(2, 1)) && !words.selectToken(QPoint(16, 1)),
          "skip whitespace and unpopulated cells");

    Terminal emptyRows;
    emptyRows.setTermSize(QSize(8, 4));
    emptyRows.insertInBuffer("prompt");
    emptyRows.setSelection(QPoint(1, 2), QPoint(8, 4));
    check(emptyRows.selectedText().isEmpty(), "ignore rows below the populated buffer");

    Terminal transcript;
    transcript.setTermSize(QSize(16, 3));
    transcript.insertInBuffer("  one  \r\n\r\n two");
    transcript.setSelection(QPoint(1, 1), QPoint(4, 3));
    const QString block("  one  \n\n two");
    check(transcript.selectedText() == block, "preserve indentation, trailing spaces and blank rows");
    transcript.insertInBuffer("\r\nthree");
    check(transcript.selectedText() == block, "follow selected content into history");
    transcript.scrollSelectionView(1);
    check(transcript.selectedText() == block && transcript.selection().top() == 1,
          "keep selection when browsing history");
    transcript.moveSelectionEnd(true, QPoint(3, 1));
    transcript.scrollSelectionView(-1);
    transcript.extendSelection(QPoint(5, 3));
    check(transcript.selectedText() == "one  \n\n two\nthree", "extend from history to the live screen");
    transcript.scrollSelectionView(1);
    transcript.extendSelection(QPoint(1, 1));
    check(transcript.selectedText().startsWith("  one"), "extend earlier than the first endpoint");
    transcript.insertInBuffer(QString("\r\n.").repeated(302));
    check(transcript.selectedText() == "three", "clip the evicted start of the selection");
    transcript.insertInBuffer("\r\n.\r\n.");
    check(transcript.selection().isNull(), "clear a fully evicted selection");

    Terminal region;
    region.setTermSize(QSize(8, 3));
    region.insertInBuffer("history\r\na\r\nb\r\nc");
    region.scrollSelectionView(1);
    region.selectToken(QPoint(2, 1));
    region.insertInBuffer("\033[2;3r\033[2;1H\033[L\033[M\033[S");
    check(region.selectedText() == "history", "live region edits preserve selected history");

    Terminal colors;
    colors.setTermSize(QSize(8, 3));
    colors.insertInBuffer("a\033[31mb\033[38;2;12;34;56mc\033[0md");
    const auto &cells = colors.currentLine();
    check(cells.at(0).fgColor.paletteIndex == DefaultForeground, "use the scheme foreground");
    check(cells.at(1).fgColor.paletteIndex == 1, "keep palette colors as indices");
    check(cells.at(2).fgColor.rgb == QColor(12, 34, 56), "preserve explicit RGB colors");
    check(cells.at(3).fgColor.paletteIndex == DefaultForeground, "restore the scheme foreground");

    int sockets[2];
    check(socketpair(AF_UNIX, SOCK_STREAM, 0, sockets) == 0, "create transport");
    pid_t pid = fork();
    check(pid >= 0, "fork");
    if (pid == 0)
        _exit(7);
    // Keep the child waitable until the PTY owner registers its event handlers.
    siginfo_t status = {};
    check(waitid(P_PID, pid, &status, WEXITED | WNOWAIT) == 0, "wait for early exit");

    PtyIFace pty(pid, sockets[0], &term, "UTF-8");
    int capacity = 4096;
    check(setsockopt(sockets[0], SOL_SOCKET, SO_SNDBUF, &capacity, sizeof(capacity)) == 0,
          "set send buffer");
    pty.changeCharset("UTF-16LE");
    check(pty.preparePaste("ab"), "confirm encoded control bytes");
    pty.changeCharset("UTF-8");
    pty.finishPaste(true);
    char bytes[8192];
    QByteArray expected = QTextCodec::codecForName("UTF-16LE")->fromUnicode(QStringLiteral("ab"));
    ssize_t size = recv(sockets[1], bytes, sizeof(bytes), 0);
    check(size == expected.size() && QByteArray(bytes, size) == expected,
          "send the confirmed encoding");

    // Flush scheduled writes directly to avoid reaping the test child until app.exec().
    QByteArray payload(262144, 'a');
    pty.writeTerm(QString::fromLatin1(payload));
    QByteArray received;
    QElapsedTimer timer;
    timer.start();
    while (received.size() < payload.size() && timer.elapsed() < 5000) {
        ssize_t size = recv(sockets[1], bytes, sizeof(bytes), MSG_DONTWAIT);
        if (size > 0)
            received.append(bytes, size);
        else
            check(errno == EAGAIN || errno == EWOULDBLOCK, "read transport");
        check(QMetaObject::invokeMethod(&pty, "flushWrites", Qt::DirectConnection), "flush");
    }
    check(received == payload, "deliver entire nonblocking paste");
    check(write(sockets[1], "z", 1) == 1, "write final output");
    close(sockets[1]);
    QTimer::singleShot(5000, [] { qFatal("Child exit did not stop the event loop"); });
    check(app.exec() == 7, "return the child exit status");
    check(term.currentLine().at(2).c == 'z', "drain final output");
}
