/*
    Modified 2026-12-12 for the ToeTerm fork.
    ThumbTerm Copyright Olli Vanhoja
    FingerTerm Copyright 2011-2012 Heikki Holstila <heikki.holstila@gmail.com>
    ToeTerm Copyright 2018 ROZZ, 2019-2022 Matti Viljanen <matti.viljanen@kapsi.fi>

    This file is part of ToeTerm.

    ToeTerm is free software: you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation, either version 2 of the License, or
    (at your option) any later version.

    ToeTerm is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with ToeTerm.  If not, see <http://www.gnu.org/licenses/>.
*/

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QThread>
#include <QTimer>
#include <cerrno>

extern "C" {
#include <pty.h>
#include <stdio.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <sys/types.h>
#include <signal.h>
#include <sys/wait.h>
}

#include "terminal.h"
#include "ptyiface.h"

PtyIFace::PtyIFace(int pid, int masterFd, Terminal *term, QString charset, QObject *parent) :
    QObject(parent),
    iTerm(term),
    iPid(pid),
    iMasterFd(masterFd),
    iFailed(false),
    iReadNotifier(nullptr),
    iTextCodec(nullptr)
{
    if (!iTerm || pid <= 0 || fcntl(masterFd, F_SETFL, O_NONBLOCK) < 0) {
        iFailed = true;
        return;
    }

    iTerm->setPtyIFace(this);

    resize(iTerm->termSize());
    connect(iTerm,SIGNAL(termSizeChanged(QSize)),this,SLOT(resize(QSize)));

    iReadNotifier = new QSocketNotifier(iMasterFd, QSocketNotifier::Read, this);
    connect(iReadNotifier,SIGNAL(activated(int)),this,SLOT(readActivated()));

    iWriteNotifier = new QSocketNotifier(masterFd, QSocketNotifier::Write, this);
    iWriteNotifier->setEnabled(false);
    connect(iWriteNotifier, SIGNAL(activated(int)), this, SLOT(flushWrites()));

    // Also detect a short-lived shell, or one whose descendants kept the PTY open.
    QTimer *childTimer = new QTimer(this);
    connect(childTimer, &QTimer::timeout, this, &PtyIFace::checkChild);
    childTimer->start(1000);
    QTimer::singleShot(0, this, SLOT(checkChild()));

    if (!charset.isEmpty())
        iTextCodec = QTextCodec::codecForName(charset.toLatin1());
    if (!iTextCodec)
        iTextCodec = QTextCodec::codecForName("UTF-8");
    iDecoder.reset(iTextCodec->makeDecoder());
}

// A zero timeout performs one nonblocking check.
static bool waitForChild(pid_t pid, int timeoutMs)
{
    QElapsedTimer timer;
    timer.start();
    do {
        const pid_t result = waitpid(pid, nullptr, WNOHANG);
        if (result == pid || (result < 0 && errno != EINTR))
            return true;
        if (timeoutMs == 0)
            break;
        QThread::msleep(10);
    } while (timer.elapsed() < timeoutMs);
    return false;
}

PtyIFace::~PtyIFace()
{
    close(iMasterFd);
    if (iPid <= 0 || waitForChild(iPid, 0))
        return;

    // Closing a PTY master sends a hangup. Allow time for normal cleanup.
    kill(iPid, SIGTERM);
    if (!waitForChild(iPid, 200)) {
        kill(iPid, SIGKILL);
        waitForChild(iPid, 200);
    }
}

void PtyIFace::checkChild()
{
    if (iPid <= 0)
        return;
    int status = 0;
    const pid_t result = waitpid(iPid, &status, WNOHANG);
    if (result == iPid || (result < 0 && errno == ECHILD)) {
        iPid = 0;
        iWriteNotifier->setEnabled(false);
        iReadNotifier->setEnabled(false);
        // Drain one final batch. Descendants can still hold and write to the PTY.
        readActivated();
        int exitCode = 0;
        if (result > 0 && WIFEXITED(status))
            exitCode = WEXITSTATUS(status);
        else if (result > 0 && WIFSIGNALED(status))
            exitCode = 128 + WTERMSIG(status);
        QCoreApplication::exit(exitCode);
    }
}

void PtyIFace::readActivated()
{
    char buffer[8192];
    int total = 0;
    while (total < 65536) {
        ssize_t size = read(iMasterFd, buffer, sizeof(buffer));
        if (size > 0) {
            iTerm->insertInBuffer(iDecoder->toUnicode(buffer, size));
            total += size;
            continue;
        }
        if (size < 0 && errno == EINTR)
            continue;
        if (size == 0 || (errno != EAGAIN && errno != EWOULDBLOCK)) {
            iReadNotifier->setEnabled(false);
            iWriteNotifier->setEnabled(false);
        }
        return;
    }
}

void PtyIFace::changeCharset(QString charset_name) {
    if (QTextCodec *codec = QTextCodec::codecForName(charset_name.toLatin1())) {
        iTextCodec = codec;
        iDecoder.reset(codec->makeDecoder());
    }
}

void PtyIFace::resize(QSize newSize)
{
    if(iPid <= 0)
        return;

    winsize winp = {};
    winp.ws_col = static_cast<unsigned short>(newSize.width());
    winp.ws_row = static_cast<unsigned short>(newSize.height());

    ioctl(iMasterFd, TIOCSWINSZ, &winp);
}

void PtyIFace::writeTerm(const QString &chars)
{
    writeBytes(iTextCodec->fromUnicode(chars));
}

bool PtyIFace::preparePaste(const QString &text)
{
    iPasteBytes = iTextCodec->fromUnicode(text);
    for (unsigned char byte : iPasteBytes) {
        if (byte < 0x20 || byte == 0x7f ||
            (iTextCodec->mibEnum() != 106 && byte >= 0x80 && byte <= 0x9f))
            return true;
    }
    return false;
}

void PtyIFace::finishPaste(bool accepted)
{
    if (accepted)
        writeBytes(iPasteBytes);
    iPasteBytes.clear();
}

void PtyIFace::writeBytes(const QByteArray &bytes)
{
    if (iPid <= 0 || !iReadNotifier->isEnabled())
        return;
    iPendingWrites.append(bytes);
    flushWrites();
}

void PtyIFace::flushWrites()
{
    while (iWriteOffset < iPendingWrites.size()) {
        ssize_t n = write(iMasterFd, iPendingWrites.constData() + iWriteOffset,
                          iPendingWrites.size() - iWriteOffset);
        if (n > 0) {
            iWriteOffset += n;
            continue;
        }
        if (n < 0 && errno == EINTR)
            continue;
        if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
            // Reclaim sent data without repeatedly copying a large unsent tail.
            if (iWriteOffset >= 8192 && iWriteOffset >= iPendingWrites.size() - iWriteOffset) {
                iPendingWrites = iPendingWrites.mid(iWriteOffset);
                iWriteOffset = 0;
            }
            iWriteNotifier->setEnabled(true);
            return;
        }
        perror("PTY write");
        break;
    }
    iWriteOffset = 0;
    iPendingWrites.clear();
    iWriteNotifier->setEnabled(false);
}
