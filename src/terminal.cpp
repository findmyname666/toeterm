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

#include <QGuiApplication>
#include <QClipboard>

#include "terminal.h"
#include "ptyiface.h"
#include "textrender.h"
#include "util.h"

Terminal::Terminal(QObject *parent) :
    QObject(parent), iRenderer(nullptr), iPtyIFace(nullptr), iUtil(nullptr),
    iTermSize(0,0), iEmitCursorChangeSignal(true),
    iShowCursor(true), iUseAltScreenBuffer(false), iAppCursorKeys(false),
    iBackBufferScrollPos(0)
{
    zeroChar.c = ' ';
    zeroChar.bgColor = defaultBgColor;
    zeroChar.fgColor = defaultFgColor;
    zeroChar.attrib = 0;

    escape = -1;

    iTermAttribs.currentFgColor = defaultFgColor;
    iTermAttribs.currentBgColor = defaultBgColor;
    iTermAttribs.currentAttrib = 0;
    iTermAttribs.cursorPos = QPoint(0,0);
    iMarginBottom = 0;
    iMarginTop = 0;

    resetBackBufferScrollPos();

    iTermAttribs_saved = iTermAttribs;
    iTermAttribs_saved_alt = iTermAttribs;

    resetTerminal();
}

void Terminal::setRenderer(TextRender* tr)
{
    iRenderer = tr;

    if(tr) {
        tr->updateTermSize();
        connect(this, SIGNAL(displayBufferChanged()), tr, SLOT(redraw()));
        connect(this, SIGNAL(cursorPosChanged(QPoint)), tr, SLOT(redraw()));
        connect(this, SIGNAL(termSizeChanged(QSize)), tr, SLOT(redraw()));
    } else {
        fprintf(stderr, "warning: null text renderer\n");
    }
}

void Terminal::setPtyIFace(PtyIFace *pty)
{
    iPtyIFace = pty;
    if(!pty) {
        fprintf(stderr, "warning: null pty iface\n");
    }
}

void Terminal::setCursorPos(QPoint pos)
{
    const int top = iTermAttribs.originMode ? iMarginTop : 1;
    const int bottom = iTermAttribs.originMode ? iMarginBottom : iTermSize.height();
    pos.setX(qBound(1, pos.x(), iTermSize.width() + 1));
    pos.setY(qBound(top, pos.y(), qMax(top, bottom)));
    if (iTermAttribs.cursorPos != pos) {
        iTermAttribs.cursorPos = pos;
        if (iEmitCursorChangeSignal)
            emit cursorPosChanged(pos);
    }
}

void Terminal::restoreAttributes(const TermAttribs &saved)
{
    const QPoint previous = cursorPos();
    iTermAttribs = saved;
    iTermAttribs.cursorPos = previous;
    setCursorPos(saved.cursorPos);
}

QPoint Terminal::cursorPos()
{
    return iTermAttribs.cursorPos;
}

bool Terminal::showCursor()
{
    if(iBackBufferScrollPos != 0)
        return false;

    return iShowCursor;
}

QList<QList<TermChar> >& Terminal::buffer()
{
    if(iUseAltScreenBuffer)
        return iAltBuffer;

    return iBuffer;
}

void Terminal::setTermSize(QSize size)
{
    size = size.expandedTo(QSize(0, 0));
    if( iTermSize != size ) {
        iMarginTop = 1;
        iMarginBottom = size.height();
        clearSelection();
        iTermSize=size;

        resetTabs();
        setCursorPos(cursorPos());

        emit termSizeChanged(size);
    }
}

void Terminal::putString(QString str, bool unEscape)
{
    if (unEscape) {
        str.replace("\\r", "\r");
        str.replace("\\n", "\n");
        str.replace("\\e", QChar(ch_ESC));
        str.replace("\\b", "\b");
        str.replace("\\t", "\t");

        //hex
        while(str.indexOf("\\x") != -1) {
            int i = str.indexOf("\\x")+2;
            QString num;
            while(num.length() < 2 && str.length()>i && Util::charIsHexDigit(str.at(i))) {
                num.append(str.at(i));
                i++;
            }
            str.remove(i-2-num.length(), num.length()+2);
            bool ok;
            str.insert(i-2-num.length(), QChar(num.toInt(&ok,16)));
        }
        //octal
        while(str.indexOf("\\0") != -1) {
            int i = str.indexOf("\\0")+2;
            QString num;
            while(num.length() < 3 && str.length()>i &&
                  (str.at(i).toLatin1() >= 48 && str.at(i).toLatin1() <= 55)) { //accept only 0-7
                num.append(str.at(i));
                i++;
            }
            str.remove(i-2-num.length(), num.length()+2);
            bool ok;
            str.insert(i-2-num.length(), QChar(num.toInt(&ok,8)));
        }
    }

    if (unEscape)
        str.replace("\\!033", "\\033");

    if(iPtyIFace)
        iPtyIFace->writeTerm(str);
}

void Terminal::keyPress(int key, unsigned int modifiers)
{
    QString toWrite;

    resetBackBufferScrollPos();

    // physical sticky shift generates key=0, mod=Qt::ShiftModifier, sticky alt: key=0, mod=0
    if (key == 0 && (modifiers == Qt::ShiftModifier || modifiers == Qt::NoModifier))
        return;

    if (key > 0xFFFF) {
        int modcode = (modifiers & Qt::ShiftModifier ? 1 : 0) |
                      (modifiers & Qt::AltModifier ? 2 : 0) |
                      (modifiers & Qt::ControlModifier ? 4 : 0);

        if (modcode == 0) {
            QString fmt;
            char cursorModif='[';
            if(iAppCursorKeys)
                cursorModif = 'O';

            switch (key)
            {
                case Qt::Key_Up:       fmt = QString("%2%1A").arg(cursorModif); break;
                case Qt::Key_Down:     fmt = QString("%2%1B").arg(cursorModif); break;
                case Qt::Key_Right:    fmt = QString("%2%1C").arg(cursorModif); break;
                case Qt::Key_Left:     fmt = QString("%2%1D").arg(cursorModif); break;
                case Qt::Key_PageUp:   fmt = "%1[5~"; break;
                case Qt::Key_PageDown: fmt = "%1[6~"; break;
                case Qt::Key_Home:     fmt = "%1OH"; break;
                case Qt::Key_End:      fmt = "%1OF"; break;
                case Qt::Key_Insert:   fmt = "%1[2~"; break;
                case Qt::Key_Delete:   fmt = "%1[3~"; break;

                case Qt::Key_F1:  fmt = "%1OP"; break;
                case Qt::Key_F2:  fmt = "%1OQ"; break;
                case Qt::Key_F3:  fmt = "%1OR"; break;
                case Qt::Key_F4:  fmt = "%1OS"; break;
                case Qt::Key_F5:  fmt = "%1[15~"; break;
                case Qt::Key_F6:  fmt = "%1[17~"; break;
                case Qt::Key_F7:  fmt = "%1[18~"; break;
                case Qt::Key_F8:  fmt = "%1[19~"; break;
                case Qt::Key_F9:  fmt = "%1[20~"; break;
                case Qt::Key_F10: fmt = "%1[21~"; break;
                case Qt::Key_F11: fmt = "%1[23~"; break;
                case Qt::Key_F12: fmt = "%1[24~"; break;
            }

            if (!fmt.isEmpty())
                toWrite += fmt.arg(ch_ESC);

        } else {
            QString fmt;
            char modChar = '1' + modcode;
            switch (key) {
                case Qt::Key_Up:       fmt = "%1[1;%2A"; break;
                case Qt::Key_Down:     fmt = "%1[1;%2B"; break;
                case Qt::Key_Right:    fmt = "%1[1;%2C"; break;
                case Qt::Key_Left:     fmt = "%1[1;%2D"; break;
                case Qt::Key_PageUp:   fmt = "%1[5;%2~"; break;
                case Qt::Key_PageDown: fmt = "%1[6;%2~"; break;
                case Qt::Key_Home:     fmt = "%1[1;%2H"; break;
                case Qt::Key_End:      fmt = "%1[1;%2F"; break;
                case Qt::Key_Insert:   fmt = "%1[2;%2~"; break;
                case Qt::Key_Delete:   fmt = "%1[3;%2~"; break;

                case Qt::Key_F1:  fmt = "%1[1;%2P"; break;
                case Qt::Key_F2:  fmt = "%1[1;%2Q"; break;
                case Qt::Key_F3:  fmt = "%1[1;%2R"; break;
                case Qt::Key_F4:  fmt = "%1[1;%2S"; break;
                case Qt::Key_F5:  fmt = "%1[15;%2~"; break;
                case Qt::Key_F6:  fmt = "%1[17;%2~"; break;
                case Qt::Key_F7:  fmt = "%1[18;%2~"; break;
                case Qt::Key_F8:  fmt = "%1[19;%2~"; break;
                case Qt::Key_F9:  fmt = "%1[20;%2~"; break;
                case Qt::Key_F10: fmt = "%1[21;%2~"; break;
                case Qt::Key_F11: fmt = "%1[23;%2~"; break;
                case Qt::Key_F12: fmt = "%1[24;%2~"; break;
            }

            if (!fmt.isEmpty())
                toWrite += fmt.arg(ch_ESC).arg(modChar);

        }

        if( key==Qt::Key_Enter || key==Qt::Key_Return ) {
            if ( (modifiers & (Qt::ShiftModifier | Qt::ControlModifier)) ==
                (Qt::ShiftModifier | Qt::ControlModifier) )
                toWrite += QChar(0x9E);
            else if (modifiers & Qt::ControlModifier)
                toWrite += QChar(0x1E); // ^^
            else if (modifiers & Qt::ShiftModifier)
                toWrite += "\n";
            else if(iNewLineMode)
                toWrite += "\r\n";
            else
                toWrite += "\r";
        }
        if( key==Qt::Key_Backspace ) {
            if ( (modifiers & (Qt::ShiftModifier | Qt::ControlModifier)) ==
                (Qt::ShiftModifier | Qt::ControlModifier) )
                toWrite += QChar(0x9F);
            else if (modifiers & Qt::ControlModifier)
                toWrite += QChar(0x1F); // ^_
            else
                toWrite += "\x7F";
        }
        if( key==Qt::Key_Tab || key==Qt::Key_Backtab ) {
            if ( key == Qt::Key_Backtab ) modifiers |= Qt::ShiftModifier;
            if (modifiers & Qt::ControlModifier) {
                char modChar = '5' + (modifiers & Qt::ShiftModifier ? 1 : 0);
                toWrite += QString("%1[1;%2I").arg(ch_ESC).arg(modChar);
            } else if (modifiers & Qt::ShiftModifier) {
                toWrite += QString("%1[Z").arg(ch_ESC);
            } else {
                toWrite += "\t";
            }
        }

        if( key==Qt::Key_Escape ) {
            if (modifiers & Qt::ShiftModifier)
                toWrite += QChar(0x9B);
            else
                toWrite += QString(1,ch_ESC);
        }

        if (!toWrite.isEmpty()) {
            if(iPtyIFace)
                iPtyIFace->writeTerm(toWrite);
        } else {
            qDebug() << "unknown special key: " << key;
        }
        return;
    }

    QChar c(key);

    if (c.isLetter()) {
        c = ((modifiers & Qt::ShiftModifier) != 0) ? c.toUpper() : c.toLower();
    }

    if((modifiers & Qt::AltModifier) != 0) {
        toWrite.append(ch_ESC);
    }

    if ((modifiers & Qt::ControlModifier) != 0) {
        char asciiVal = c.toUpper().toLatin1();

        if (asciiVal >= 0x41 && asciiVal <= 0x5f) {
            // Turn uppercase characters into their control code equivalent
            toWrite.append(asciiVal - 0x40);
        } else {
            qWarning() << "Ctrl+" << c << " does not translate into a control code";
        }
    } else {
        toWrite.append(c);
    }

    if (iPtyIFace) {
        iPtyIFace->writeTerm(toWrite);
    }
    return;
}

void Terminal::insertInBuffer(const QString& chars)
{
    if (iTermSize.isEmpty()) {
        fprintf(stderr, "null size terminal\n");
        return;
    }

    iEmitCursorChangeSignal = false;

    QChar ch;
    char latin;

    for(int i=0; i<chars.size(); i++) {
        ch = chars.at(i);
        latin = ch.toLatin1();
        if (escape == ']' && (latin == '\a' || (pendingOscTerminator && latin == '\\'))) {
            if (!sequenceTooLong)
                oscSequence(escSeq);
            escape = -1;
            pendingOscTerminator = false;
            escSeq.clear();
            continue;
        }
        if (latin == ch_ESC) {
            pendingOscTerminator = escape == ']';
            if (!pendingOscTerminator) {
                escape = 0;
                escSeq.clear();
                sequenceTooLong = false;
            }
            continue;
        }
        if (pendingOscTerminator) {
            // ESC followed by anything except backslash starts a new sequence.
            pendingOscTerminator = false;
            escape = 0;
            escSeq.clear();
            sequenceTooLong = false;
        }
        if(latin=='\n' || latin==11 || latin==12) {  // line feed, vertical tab or form feed
            if(cursorPos().y()==iMarginBottom) {
                scrollFwd(1);
                if(iNewLineMode)
                    setCursorPos(QPoint(1,cursorPos().y()));
            }
            else if(cursorPos().x() <= termSize().width()) // ignore newline after <termwidth> cols (terminfo: xenl)
            {
                if(iNewLineMode)
                    setCursorPos(QPoint(1,cursorPos().y()+1));
                else
                    setCursorPos(QPoint(cursorPos().x(), cursorPos().y()+1));
            }
        }
        else if(latin=='\r') {  // carriage return
            setCursorPos(QPoint(1,cursorPos().y()));
        }
        else if(latin=='\b' || latin==127) {  //backspace & del (only move cursor, don't erase)
            setCursorPos(QPoint(cursorPos().x()-1,cursorPos().y()));
        }
        else if(latin=='\a') {  // BEL
            iUtil->bellAlert();
        }
        else if(latin=='\t') {  //tab
            if (cursorPos().y() > 0 && cursorPos().y() <= iTabStops.size()) {
                for(int i=0; i<iTabStops[cursorPos().y()-1].count(); i++) {
                    if(iTabStops[cursorPos().y()-1][i] > cursorPos().x()) {
                        setCursorPos(QPoint( iTabStops[cursorPos().y()-1][i], cursorPos().y() ));
                        break;
                    }
                }
            }
        }
        else if(latin==14 || latin==15) {  //SI and SO, related to character set... ignore
        }
        else {
            if( escape>=0 ) {
                if (escape == 0) {
                    if (latin != '[' && latin != ']' && !multiCharEscapes.contains(latin)) {
                        escControlChar(QByteArray(1, latin));
                        escape = -1;
                        continue;
                    }
                    escape = latin;
                    escSeq += ch;
                    continue;
                }

                // Keep consuming oversized sequences until their terminator.
                if (escSeq.size() < 4096)
                    escSeq += ch;
                else
                    sequenceTooLong = true;

                if (escape == '[' && latin >= 64 && latin <= 126 && latin != '[') {
                    if (!sequenceTooLong)
                        ansiSequence(escSeq);
                } else if (multiCharEscapes.contains(static_cast<char>(escape))) {
                    escControlChar(escSeq);
                } else {
                    continue;
                }
                escape = -1;
                escSeq.clear();
            } else {
                if (ch.isPrint())
                    insertAtCursor(ch, !iReplaceMode);

            }
        }
    }

    iEmitCursorChangeSignal = true;
    emit displayBufferChanged();
}

void Terminal::insertAtCursor(QChar c, bool overwriteMode, bool advanceCursor)
{
    if(cursorPos().x() > iTermSize.width() && advanceCursor) {
        if(iTermAttribs.wrapAroundMode) {
            if(cursorPos().y()>=iMarginBottom) {
                scrollFwd(1);
                setCursorPos(QPoint(1, cursorPos().y()));
            } else {
                setCursorPos(QPoint(1, cursorPos().y()+1));
            }
        } else {
            setCursorPos(QPoint(iTermSize.width(), cursorPos().y()));
        }
    }

    QList<TermChar> &curLine = currentLine();

    while(curLine.size() < cursorPos().x() )
        curLine.append(zeroChar);

    if (!overwriteMode) {
        curLine.insert(cursorPos().x()-1, zeroChar);
        if (curLine.size() > iTermSize.width())
            curLine.removeLast();
    }

    curLine[cursorPos().x()-1].c = c;
    curLine[cursorPos().x()-1].fgColor = iTermAttribs.currentFgColor;
    curLine[cursorPos().x()-1].bgColor = iTermAttribs.currentBgColor;
    curLine[cursorPos().x()-1].attrib = iTermAttribs.currentAttrib;

    if (advanceCursor) {
        setCursorPos(QPoint(cursorPos().x()+1,cursorPos().y()));
    }
}

void Terminal::eraseLineAtCursor(int from, int to)
{
    QList<TermChar> &curLine = currentLine();

    if(from==-1 && to==-1) {
        from = 1;
        to = iTermSize.width();
    }

    if(from < 1)
        from=1;
    from--;

    if (to < 1 || to > iTermSize.width())
        to = iTermSize.width();
    to--;

    if(from>to)
        return;

    while(curLine.size() <= to)
        curLine.append(zeroChar);

    for(int i=from; i<=to; i++) {
        curLine[i].c = ' ';
        curLine[i].fgColor = iTermAttribs.currentFgColor;
        curLine[i].bgColor = iTermAttribs.currentBgColor;
        curLine[i].attrib = iTermAttribs.currentAttrib;
    }
}

void Terminal::clearAll(bool wholeBuffer)
{
    if (wholeBuffer || iSelection.bottom() > 0)
        clearSelection();
    if(wholeBuffer) {
        backBuffer().clear();
        resetBackBufferScrollPos();
    }
    QList<QList<TermChar>> &buf = buffer();
    for (int i = iMarginTop-1; i < iMarginBottom-1; i++) {
        while (buf.size() <= i)
            buf.append(QList<TermChar>());
        for (int j = 0; j < iTermSize.width(); j++) {
            while (buf[i].size() <= j)
                buf[i].append(zeroChar);
            buf[i][j].c = ' ';
            buf[i][j].fgColor = iTermAttribs.currentFgColor;
            buf[i][j].bgColor = iTermAttribs.currentBgColor;
            buf[i][j].attrib = iTermAttribs.currentAttrib;
        }
    }
    setCursorPos(QPoint(1,1));
}


void Terminal::ansiSequence(const QString& seq)
{
    if(seq.length() <= 1 || seq.at(0)!='[')
        return;

    QChar cmdChar = seq.at(seq.length()-1);
    QString extra;
    QList<int> params;

    int x=1;
    while(x<seq.length()-1 && !QChar(seq.at(x)).isNumber())
        x++;

    QList<QString> tmp = seq.mid(x,seq.length()-x-1).split(';');
    foreach(const QString &b, tmp) {
        bool ok=false;
        int t = b.toInt(&ok);
        if(ok) {
            params.append(t);
        }
    }
    if(x>1)
        extra = seq.mid(1,x-1);

    bool unhandled = false;

    switch(cmdChar.toLatin1())
    {
    case 'A': //cursor up
        if(!extra.isEmpty()) {
            unhandled=true;
            break;
        }
        if(params.count()<1)
            params.append(1);
        if(params.at(0)==0)
            params[0]=1;
        setCursorPos(QPoint( cursorPos().x(), qMax(iMarginTop, cursorPos().y()-params.at(0)) ));
        break;
    case 'B': //cursor down
        if(!extra.isEmpty()) {
            unhandled=true;
            break;
        }
        if(params.count()<1)
            params.append(1);
        if(params.at(0)==0)
            params[0]=1;
        setCursorPos(QPoint( cursorPos().x(), qMin(iMarginBottom, cursorPos().y()+params.at(0)) ));
        break;
    case 'C': //cursor fwd
        if(!extra.isEmpty()) {
            unhandled=true;
            break;
        }
        if(params.count()<1)
            params.append(1);
        if(params.at(0)==0)
            params[0]=1;
        setCursorPos(QPoint( qMin(iTermSize.width(),cursorPos().x()+params.at(0)), cursorPos().y() ));
        break;
    case 'D': //cursor back
        if(!extra.isEmpty()) {
            unhandled=true;
            break;
        }
        if(params.count()<1)
            params.append(1);
        if(params.at(0)==0)
            params[0]=1;
        setCursorPos(QPoint( qMax(1,cursorPos().x()-params.at(0)), cursorPos().y() ));
        break;
    case 'E': //cursor next line
        if(!extra.isEmpty()) {
            unhandled=true;
            break;
        }
        if(params.count()<1)
            params.append(1);
        if(params.at(0)==0)
            params[0]=1;
        setCursorPos(QPoint( 1, qMin(iMarginBottom, cursorPos().y()+params.at(0)) ));
        break;
    case 'F': //cursor prev line
        if(!extra.isEmpty()) {
            unhandled=true;
            break;
        }
        if(params.count()<1)
            params.append(1);
        if(params.at(0)==0)
            params[0]=1;
        setCursorPos(QPoint( 1, qMax(iMarginTop, cursorPos().y()-params.at(0)) ));
        break;
    case 'G': //go to column
        if(!extra.isEmpty()) {
            unhandled=true;
            break;
        }
        if(params.count()<1)
            params.append(1);
        if(params.at(0)==0)
            params[0]=1;
        setCursorPos(QPoint( params.at(0), cursorPos().y() ));
        break;
    case 'H': //cursor pos
    case 'f': //cursor pos
        if(!extra.isEmpty()) {
            unhandled=true;
            break;
        }
        while(params.count()<2)
            params.append(1);
        if (iTermAttribs.originMode)
            setCursorPos(QPoint( params.at(1), params.at(0)+iMarginTop-1 ));
        else
            setCursorPos(QPoint( params.at(1), params.at(0) ));
        break;
    case 'J': //erase data
        if(!extra.isEmpty() && extra!="?") {
            unhandled=true;
            break;
        }
        if(params.count()>=1 && params.at(0)==1) {
            eraseLineAtCursor(1,cursorPos().x());
            QList<QList<TermChar>> &buf = buffer();
            for (int i = 0; i < cursorPos().y()-1; i++) {
                for (int j = 0; j < iTermSize.width(); j++) {
                    if (buf[i].size() <= j)
                        buf[i].append(zeroChar);
                    buf[i][j].c = ' ';
                    buf[i][j].fgColor = iTermAttribs.currentFgColor;
                    buf[i][j].bgColor = iTermAttribs.currentBgColor;
                    buf[i][j].attrib = iTermAttribs.currentAttrib;
                }
            }
        } else if(params.count()>=1 && params.at(0)==2) {
            clearAll();
        } else {
            eraseLineAtCursor(cursorPos().x());
            QList<QList<TermChar>> &buf = buffer();
            for (int i = cursorPos().y(); i < iTermSize.height(); i++) {
                if (buf.size() <= i)
                    buf.append(QList<TermChar>());
                for (int j = 0; j < iTermSize.width(); j++) {
                    if (buf[i].size() <= j)
                        buf[i].append(zeroChar);
                    buf[i][j].c = ' ';
                    buf[i][j].fgColor = iTermAttribs.currentFgColor;
                    buf[i][j].bgColor = iTermAttribs.currentBgColor;
                    buf[i][j].attrib = iTermAttribs.currentAttrib;
                }
            }
        }
        break;
    case 'K': //erase in line
        if(!extra.isEmpty() && extra!="?") {
            unhandled=true;
            break;
        }
        if(params.count()>=1 && params.at(0)==1) {
            eraseLineAtCursor(1,cursorPos().x());
        }
        else if(params.count()>=1 && params.at(0)==2) {
            QList<TermChar> &line = currentLine();
            for (int i = 0; i < iTermSize.width(); i++) {
                if (line.size() <= i)
                    line.append(zeroChar);
                line[i].c = ' ';
                line[i].fgColor = iTermAttribs.currentFgColor;
                line[i].bgColor = iTermAttribs.currentBgColor;
                line[i].attrib = iTermAttribs.currentAttrib;
            }
        } else {
            eraseLineAtCursor(cursorPos().x());
        }
        break;

    case 'L':  // insert lines
        if(!extra.isEmpty()) {
            unhandled=true;
            break;
        }
        if(cursorPos().y() < iMarginTop || cursorPos().y() > iMarginBottom)
            break;
        if(params.count()<1)
            params.append(1);
        if(params.at(0)==0)
            params[0]=1;
        scrollBack(params.at(0), cursorPos().y());
        setCursorPos(QPoint(1,cursorPos().y()));
        break;
    case 'M':  // delete lines
        if(!extra.isEmpty()) {
            unhandled=true;
            break;
        }
        if(cursorPos().y() < iMarginTop || cursorPos().y() > iMarginBottom)
            break;
        if(params.count()<1)
            params.append(1);
        if(params.at(0)==0)
            params[0]=1;
        scrollFwd(params.at(0), cursorPos().y());
        setCursorPos(QPoint(1,cursorPos().y()));
        break;

    case 'P': // delete characters
    case '@': // insert blank characters
    case 'X': { // erase characters without moving the cursor
        if (!extra.isEmpty()) {
            unhandled = true;
            break;
        }
        int column = cursorPos().x() - 1;
        int available = iTermSize.width() - column;
        if (available <= 0)
            break;
        int count = qBound(1, params.value(0, 1), available);
        if (cmdChar == 'X') {
            eraseLineAtCursor(column + 1, column + count);
            break;
        }
        QList<TermChar> &line = currentLine();
        while (line.size() < iTermSize.width())
            line.append(zeroChar);
        TermChar blank = zeroChar;
        blank.fgColor = iTermAttribs.currentFgColor;
        blank.bgColor = iTermAttribs.currentBgColor;
        blank.attrib = iTermAttribs.currentAttrib;
        for (int i = 0; i < available; ++i) {
            if (cmdChar == 'P')
                line[column + i] = i + count < available ? line[column + i + count] : blank;
            else {
                int j = available - i - 1;
                line[column + j] = j >= count ? line[column + j - count] : blank;
            }
        }
        break;
    }

    case 'S':  // scroll up n lines
        if(params.count()<1)
            params.append(1);
        if(params.at(0)==0)
            params[0]=1;
        scrollFwd(params.at(0));
        break;
    case 'T':  // scroll down n lines
        if(params.count()<1)
            params.append(1);
        if(params.at(0)==0)
            params[0]=1;
        scrollBack(params.at(0));
        break;

    case 'Z': // back tab
        if (cursorPos().y() > 0 && cursorPos().y() <= iTabStops.size()) {
            for(int i=iTabStops[cursorPos().y()-1].count()-1; i>=0; i--) {
                if(iTabStops[cursorPos().y()-1][i] < cursorPos().x()) {
                    setCursorPos(QPoint( iTabStops[cursorPos().y()-1][i], cursorPos().y() ));
                    break;
                }
            }
        }
        break;

    case 'c': // vt100 identification
        if(params.count()==0)
            params.append(0);
        if(params.count()==1 && params.at(0)==0) {
            QString toWrite = QString("%1[?1;2c").arg(ch_ESC).toLatin1();
            if(iPtyIFace)
                iPtyIFace->writeTerm(toWrite);
        } else unhandled=true;
        break;

    case 'd': //go to row
        if(!extra.isEmpty()) {
            unhandled=true;
            break;
        }
        if(params.count()<1)
            params.append(1);
        if(params.at(0)==0)
            params[0]=1;
        setCursorPos(QPoint( cursorPos().x(), params.at(0) ));
        break;

    case 'g': //tab stop manipulation
        if(params.count()==0)
            params.append(0);
        if(params.at(0)==0 && extra=="") {  //clear tab at current position
            if (cursorPos().y() > 0 && cursorPos().y() <= iTabStops.size()) {
                int idx = iTabStops[cursorPos().y()-1].indexOf(cursorPos().x());
                if(idx != -1)
                    iTabStops[cursorPos().y()-1].removeAt(idx);
            }
        }
        else if(params.at(0)==3 && extra=="") {  //clear all tabs
            iTabStops.clear();
        }
        break;

    case 'n':
        if(params.count()>=1 && params.at(0)==6 && extra=="") {  // write cursor pos
            QString toWrite = QString("%1[%2;%3R").arg(ch_ESC).arg(cursorPos().y()).arg(cursorPos().x()).toLatin1();
            if(iPtyIFace)
                iPtyIFace->writeTerm(toWrite);
        } else unhandled=true;
        break;

    case 'p':
        if(extra=="!") {  // reset terminal
            resetTerminal();
        } else unhandled=true;
        break;

    case 's': //save cursor
        if(!extra.isEmpty()) {
            unhandled=true;
            break;
        }
        iTermAttribs_saved = iTermAttribs;
        break;
    case 'u': //restore cursor
        if(!extra.isEmpty()) {
            unhandled=true;
            break;
        }
        restoreAttributes(iTermAttribs_saved);
        break;

    case 'm': //graphics mode
        if(!extra.isEmpty()) {
            unhandled=true;
            break;
        }
        if(params.count() > 0) {
            // xterm 256-colour support
            if(params.count() > 2 && (params[0] == 38 || params[0] == 48)) {
                // indexed 256-color
                if(params.count() == 3 && params[1] == 5 &&
                   params[2] >= 0 && params[2] <= 255) {
                    if(params[0] == 38)
                        iTermAttribs.currentFgColor = TerminalColor(params[2]);
                    else
                        iTermAttribs.currentBgColor = TerminalColor(params[2]);
                }
                // truecolor (KDE konsole)
                else if(params.count() == 5 && params[1] == 2 &&
                        params[2] >= 0 && params[2] <= 255 && // r
                        params[3] >= 0 && params[3] <= 255 && // g
                        params[4] >= 0 && params[4] <= 255) { // b
                    if(params[0] == 38) {
                        iTermAttribs.currentFgColor = QColor(params[2], params[3], params[4]);
                    }
                    else {
                        iTermAttribs.currentBgColor = QColor(params[2], params[3], params[4]);
                    }
                }
                // truecolor (ISO-8613-6)
                else if(params.count() == 6 && params[1] == 2 &&
                        // params[2] is color space identifier - ignored
                        params[3] >= 0 && params[3] <= 255 && // r
                        params[4] >= 0 && params[4] <= 255 && // g
                        params[5] >= 0 && params[5] <= 255) { // b
                    if(params[0] == 38) {
                        iTermAttribs.currentFgColor = QColor(params[3], params[4], params[5]);
                    }
                    else {
                        iTermAttribs.currentBgColor = QColor(params[3], params[4], params[5]);
                    }
                }
                break;
            }

            if(params.contains(0)) {
                iTermAttribs.currentFgColor = defaultFgColor;
                iTermAttribs.currentBgColor = defaultBgColor;
                iTermAttribs.currentAttrib = attribNone;
            }
            if(params.contains(1))
                iTermAttribs.currentAttrib |= attribBold;
            if(params.contains(4))
                iTermAttribs.currentAttrib |= attribUnderline;
            if(params.contains(7))
                iTermAttribs.currentAttrib |= attribNegative;

            if(params.contains(22))
                iTermAttribs.currentAttrib &= ~attribBold;
            if(params.contains(24))
                iTermAttribs.currentAttrib &= ~attribUnderline;
            if(params.contains(27))
                iTermAttribs.currentAttrib &= ~attribNegative;

            foreach(int p, params) {
                if(p >= 30 && p<= 37) {
                    iTermAttribs.currentFgColor = TerminalColor(p-30);
                }
                if(p >= 40 && p<= 47) {
                    iTermAttribs.currentBgColor = TerminalColor(p-40);
                }
            }

            // high-intensity regular-weight extension (nonstandard)
            foreach(int p, params) {
                if(p >= 90 && p<= 97) {
                    iTermAttribs.currentFgColor = TerminalColor(p-90+8);
                }
                if(p >= 100 && p<= 107) {
                    iTermAttribs.currentBgColor = TerminalColor(p-100+8);
                }
            }

            if(params.contains(39))
                iTermAttribs.currentFgColor = defaultFgColor;
            if(params.contains(49))
                iTermAttribs.currentBgColor = defaultBgColor;
        } else {
            iTermAttribs.currentFgColor = defaultFgColor;
            iTermAttribs.currentBgColor = defaultBgColor;
            iTermAttribs.currentAttrib = attribNone;
        }
        break;

    case 'h':
        if(params.count()>=1 && params.contains(1) && extra=="?") { // application cursor keys
            iAppCursorKeys = true;
        }
        else if(params.count()>=1 && params.contains(3) && extra=="?") { //column mode
            // not supported, just clear screen, move cursor home & reset scrolling region
            clearAll();
            resetTabs();
            iMarginTop = 1;
            iMarginBottom = iTermSize.height();
        }
        else if(params.count()>=1 && params.contains(6) && extra=="?") { //origin mode enable
            iTermAttribs.originMode = true;
        }
        else if(params.count()>=1 && params.contains(7) && extra=="?") { //wraparound mode enable
            iTermAttribs.wrapAroundMode = true;
        }
        else if(params.count()>=1 && params.contains(12) && extra=="?") { // start blinking cursor
            // just ignore, we don't blink
        }
        else if(params.count()>=1 && params.contains(25) && extra=="?") { // show cursor
            iShowCursor = true;
        }
        else if(params.count()>=1 && params.contains(1049) && extra=="?") { //use alt screen buffer & save cursor
            iTermAttribs_saved_alt = iTermAttribs;
            iUseAltScreenBuffer = true;
            iMarginTop = 1;
            iMarginBottom = iTermSize.height();
            resetBackBufferScrollPos();

            clearAll();
            resetTabs();
            emit displayBufferChanged();
        }
        else if(params.count()>=1 && params.contains(4) && extra=="") {
            iReplaceMode = true;
        }
        else if(params.count()>=1 && params.contains(20) && extra=="") {
            iNewLineMode = true;
        }
        else unhandled=true;
        break;

    case 'l':
        if(params.count()>=1 && params.contains(1) && extra=="?") { // normal cursor keys
            iAppCursorKeys = false;
        }
        else if(params.count()>=1 && params.contains(3) && extra=="?") { //column mode
            // not supported, just clear screen, move cursor home & reset scrolling region
            clearAll();
            resetTabs();
            iMarginTop = 1;
            iMarginBottom = iTermSize.height();
        }
        else if(params.count()>=1 && params.contains(6) && extra=="?") { //origin mode disable
            iTermAttribs.originMode = false;
        }
        else if(params.count()>=1 && params.contains(7) && extra=="?") { //wraparound mode disable
            iTermAttribs.wrapAroundMode = false;
        }
        else if(params.count()>=1 && params.contains(12) && extra=="?") { // stop blinking cursor
            // no need to do anything, we don't blink
        }
        else if(params.count()>=1 && params.contains(25) && extra=="?") { // hide cursor
            iShowCursor = false;
        }
        else if(params.count()>=1 && params.contains(1049) && extra=="?") { //return from alt screen buffer & restore cursor
            iUseAltScreenBuffer = false;
            iMarginBottom = iTermSize.height();
            iMarginTop = 1;
            restoreAttributes(iTermAttribs_saved_alt);
            resetBackBufferScrollPos();
            resetTabs();
            emit displayBufferChanged();
        }

        else if(params.count()>=1 && params.contains(4) && extra=="") {
            iReplaceMode = false;
        }
        else if(params.count()>=1 && params.contains(20) && extra=="") {
            iNewLineMode = false;
        }
        else unhandled=true;
        break;

    case 'r':  // scrolling region
        if(!extra.isEmpty()) {
            unhandled=true;
            break;
        }
        if(params.count() < 2) {
            while(params.count() < 2)
                params.append(1);
            params[0] = 1;
            params[1] = iTermSize.height();
        }
        if (params.at(0) < 1 || params.at(0) > params.at(1) ||
            params.at(1) > iTermSize.height())
            break;
        iMarginTop = params.at(0);
        iMarginBottom = params.at(1);
        setCursorPos(QPoint( 1, iMarginTop ));
        break;

    case 't': // window manipulation (XTWINOPS)
        break;

    default:
        unhandled=true;
        break;
    }

    if (unhandled)
        fprintf(stderr, "Unhandled ANSI sequence\n");
}

void Terminal::oscSequence(const QString& seq)
{
    if(seq.length() <= 1 || seq.at(0)!=']')
        return;

    // set window title
    if( seq.length() >= 3 && seq.at(0)==']' &&
        (seq.at(1)=='0' || seq.at(1)=='2') &&
        seq.at(2)==';' )
    {
        iUtil->setWindowTitle(seq.mid(3));
        return;
    }

    fprintf(stderr, "Unhandled OSC sequence\n");
}

void Terminal::escControlChar(const QString& seq)
{
    QChar ch;

    if(seq.length()==1) {
        ch = seq.at(0);
    } else if (seq.length()>1 ){ // control sequences longer than 1 characters
        if( seq.at(0) == '(' || seq.at(0)==')' ) // character set, ignore this for now...
            return;
        if( seq.at(0) == '#' && seq.at(1)=='8' ) { // test mode, fill screen with 'E'
            clearSelection();
            resetBackBufferScrollPos();
            TermChar cell = zeroChar;
            cell.c = 'E';
            QList<TermChar> row;
            for (int column = 0; column < termSize().width(); ++column)
                row.append(cell);
            buffer().clear();
            for (int line = 0; line < termSize().height(); ++line)
                buffer().append(row);
            setCursorPos(QPoint(1, 1));
            return;
        }
    }

    char latin = ch.toLatin1();

    if(latin=='7') { //save cursor
        iTermAttribs_saved = iTermAttribs;
    }
    else if(latin=='8') { //restore cursor
        restoreAttributes(iTermAttribs_saved);
    }
    else if(latin=='>' || latin=='=') { //app keypad/normal keypad - ignore these for now...
    }

    else if(latin=='H') {  // set a tab stop at cursor position
        while(iTabStops.size() < cursorPos().y())
            iTabStops.append(QList<int>());

        iTabStops[cursorPos().y()-1].append(cursorPos().x());
        qSort(iTabStops[cursorPos().y()-1]);
    }
    else if(latin=='D') {  // cursor down/scroll down one line
        if (cursorPos().y() == iMarginBottom)
            scrollFwd(1);
        else
            setCursorPos(cursorPos() + QPoint(0, 1));
    }
    else if(latin=='M') {  // cursor up/scroll up one line
        if (cursorPos().y() == iMarginTop)
            scrollBack(1);
        else
            setCursorPos(cursorPos() - QPoint(0, 1));
    }

    else if(latin=='E') {  // new line
        if(cursorPos().y()==iMarginBottom) {
            scrollFwd(1);
            setCursorPos(QPoint(1,cursorPos().y()));
        } else {
            setCursorPos(QPoint(1,cursorPos().y()+1));
        }
    }
    else if(latin=='c') {  // full reset
        resetTerminal();
    }
    else if(latin=='g') {  // visual bell
        iUtil->bellAlert();
    }
    else {
        fprintf(stderr, "Unhandled escape sequence\n");
    }
}

QList<TermChar>& Terminal::currentLine()
{
    while(buffer().size() <= cursorPos().y()-1)
        buffer().append(QList<TermChar>());

    if( cursorPos().y() >= 1 &&
            cursorPos().y() <= buffer().size() )
    {
        return buffer()[cursorPos().y()-1];
    }

    // we shouldn't get here
    return buffer()[buffer().size()-1];
}

const QStringList Terminal::printableLinesFromCursor(int lines, bool withEmptyLines)
{
    QStringList ret;

    int start = cursorPos().y() - lines;
    int end = cursorPos().y() + (withEmptyLines ? lines : 0);

    for(int l=start-1; l<end; l++) {
        ret.append("");
        if(l >= 0 && l < buffer().size()) {
            for(int i=0; i<buffer()[l].size(); i++) {
                if(buffer()[l][i].c.isPrint())
                    ret[ret.size()-1].append(buffer()[l][i].c);
            }
        }
    }

    return ret;
}

void Terminal::scrollBack(int lines, int insertAt)
{
    const bool atCursor = insertAt != -1;
    if (!atCursor)
        insertAt = iMarginTop;
    if (lines <= 0 || insertAt < iMarginTop || insertAt > iMarginBottom)
        return;

    lines = qMin(lines, iMarginBottom - insertAt + 1);
    if (iSelection.bottom() >= insertAt && iSelection.top() <= iMarginBottom)
        clearSelection();
    --insertAt;

    while (buffer().size() < iMarginBottom)
        buffer().append(QList<TermChar>());
    for (int line = 0; line < lines; ++line) {
        buffer().insert(insertAt, QList<TermChar>());
        buffer().removeAt(iMarginBottom);
    }
}

void Terminal::scrollFwd(int lines, int removeAt)
{
    const bool atCursor = removeAt != -1;
    if (!atCursor)
        removeAt = iMarginTop;
    if (lines <= 0 || removeAt < iMarginTop || removeAt > iMarginBottom)
        return;

    lines = qMin(lines, iMarginBottom - removeAt + 1);
    const bool fullScreenScroll = !atCursor && !iUseAltScreenBuffer &&
                                  removeAt == 1 && iMarginBottom == iTermSize.height();
    const bool archivesRows = !iUseAltScreenBuffer && !atCursor;
    const bool inHistory = !iSelection.isNull() && iSelection.bottom() <= 0;
    if (!fullScreenScroll && ((iSelection.bottom() >= removeAt && iSelection.top() <= iMarginBottom) ||
                              (archivesRows && iSelection.top() <= 0 && !inHistory)))
        clearSelection();
    const int count = lines;
    --removeAt;

    while(buffer().size() < iMarginBottom)
        buffer().append(QList<TermChar>());

    while(lines>0) {
        buffer().insert(iMarginBottom, QList<TermChar>());

        if (!iUseAltScreenBuffer && !atCursor) {
            if (iBackBuffer.size() >= maxScrollBackLines)
                iBackBuffer.removeFirst();
            iBackBuffer.append(buffer().takeAt(removeAt));
        }
        else
            buffer().removeAt(removeAt);

        lines--;
    }

    if (archivesRows && iBackBufferScrollPos > 0)
        iBackBufferScrollPos = qMin(iBackBuffer.size(), iBackBufferScrollPos + count);
    if (!iSelection.isNull() && (fullScreenScroll || (archivesRows && inHistory))) {
        iSelection.translate(0, -count);
        const int oldest = 1 - iBackBuffer.size();
        if (iSelection.bottom() < oldest)
            clearSelection();
        else {
            if (iSelection.top() < oldest)
                iSelection.setTopLeft(QPoint(1, oldest));
            emit selectionChanged();
        }
    } else if (!iSelection.isNull() && archivesRows && iBackBufferScrollPos > 0) {
        emit selectionChanged();
    }
}

void Terminal::resetTerminal()
{
    iBuffer.clear();
    iAltBuffer.clear();
    iBackBuffer.clear();

    iTermAttribs.currentFgColor = defaultFgColor;
    iTermAttribs.currentBgColor = defaultBgColor;
    iTermAttribs.currentAttrib = 0;
    iTermAttribs.cursorPos = QPoint(1,1);
    iTermAttribs.wrapAroundMode = true;
    iTermAttribs.originMode = false;

    iTermAttribs_saved = iTermAttribs;
    iTermAttribs_saved_alt = iTermAttribs;

    iMarginBottom = iTermSize.height();
    iMarginTop = 1;

    iShowCursor = true;
    iUseAltScreenBuffer = false;
    iAppCursorKeys = false;
    iReplaceMode = false;
    iNewLineMode = false;

    resetBackBufferScrollPos();

    resetTabs();
    clearSelection();
}

void Terminal::resetTabs()
{
    iTabStops.clear();
    for(int i=0; i<iTermSize.height(); i++) {
        int tab=1;
        iTabStops.append(QList<int>());
        while(tab <= iTermSize.width()) {
            iTabStops.last().append(tab);
            tab += 8;
        }
    }
}

QString Terminal::clipboardText() const
{
    return QGuiApplication::clipboard()->text();
}

bool Terminal::preparePaste(const QString &text)
{
    return iPtyIFace && iPtyIFace->preparePaste(text);
}

void Terminal::finishPaste(bool accepted)
{
    if (iPtyIFace) {
        if (accepted)
            resetBackBufferScrollPos();
        iPtyIFace->finishPaste(accepted);
    }
}

const QStringList Terminal::grabURLsFromBuffer()
{
    QStringList ret;
    QByteArray buf;

    //backbuffer
    if ((iUtil->settingsValue("gen/grabUrlsFromBackbuffer").toBool()
         && !iUseAltScreenBuffer)
        || backBufferScrollPos() > 0)  //a lazy workaround: just grab everything when the buffer is being scrolled (TODO: make a proper fix)
    {
        for (int i=0; i<iBackBuffer.size(); i++) {
            for (int j=0; j<iBackBuffer[i].size(); j++) {
                if (iBackBuffer[i][j].c.isPrint())
                    buf.append(iBackBuffer[i][j].c);
                else if (iBackBuffer[i][j].c == 0)
                    buf.append(' ');
            }
            if (iBackBuffer[i].size() < iTermSize.width())
                buf.append(' ');
        }
    }

    //main buffer
    for (int i=0; i<buffer().size(); i++) {
        for (int j=0; j<buffer()[i].size(); j++) {
            if (buffer()[i][j].c.isPrint())
                buf.append(buffer()[i][j].c);
            else if (buffer()[i][j].c == 0)
                buf.append(' ');
        }
        if (buffer()[i].size() < iTermSize.width())
            buf.append(' ');
    }

    /* http://blog.mattheworiordan.com/post/13174566389/url-regular-expression-for-links-with-or-without-the */
    static QRegularExpression re("("
                   "(" // brackets covering match for protocol (optional) and domain
                     "([A-Za-z]{3,9}:(?:\\/\\/)?)" // match protocol, allow in format http:// or mailto:
                     "(?:[\\-;:&=\\+\\$,\\w]+@)?" // allow something@ for email addresses
                     "[A-Za-z0-9\\.\\-]+" // anything looking at all like a domain, non-unicode domains
                     "|" // or instead of above
                     "(?:www\\.|[\\-;:&=\\+\\$,\\w]+@)" // starting with something@ or www.
                     "[A-Za-z0-9\\.\\-]+"   // anything looking at all like a domain
                   ")"
                   "(" // brackets covering match for path, query string and anchor
                     "(?:\\/[\\+~%\\/\\.\\w\\-]*)" // allow optional /path
                     "?\\?""?(?:[\\-\\+=&;%@\\.\\w]*)" // allow optional query string starting with ?
                     "#?(?:[\\.\\!\\/\\\\\\w]*)" // allow optional anchor #anchor
                   ")?" // make URL suffix optional
               ")");

    QRegularExpressionMatchIterator i = re.globalMatch(buf);
    while (i.hasNext()) {
        QRegularExpressionMatch match = i.next();
        QString word = match.captured(1);
        ret << word;
    }

    ret.removeDuplicates();
    return ret;
}

QList<QObject*> Terminal::getActions()
{
    QString actionsString = iUtil->settingsValue("gen/actions").toString();
    QStringList actions = actionsString.split(action_sep);

    QList<QObject*> actionItems;

    foreach(auto const &actionData, actions) {
        QStringList action = actionData.split(field_sep);
        Q_ASSERT(action.size() == 3);
        actionItems << new ActionItem(action[0], action[1], action[2]);
    }

    return actionItems;
}

void Terminal::addAction(QString newTitle, QString newCommand, QString newDisableOn)
{
    auto actions = getActions();
    actions.append(new ActionItem(newTitle, newCommand, newDisableOn));
    saveActions(actions);
}

void Terminal::updateAction(int index, QString newTitle, QString newCommand, QString newDisableOn)
{
    auto actions = getActions();
    Q_ASSERT(actions.size() > index);
    static_cast<ActionItem*>(actions.at(index))->setTitle(newTitle);
    static_cast<ActionItem*>(actions.at(index))->setCommand(newCommand);
    static_cast<ActionItem*>(actions.at(index))->setDisableOn(newDisableOn);
    saveActions(actions);
}

void Terminal::deleteAction(int index)
{
    auto actions = getActions();
    Q_ASSERT(actions.size() > index);
    actions.removeAt(index);
    saveActions(actions);
}

void Terminal::saveActions(QList<QObject*> actions)
{
    QStringList actionStrings;
    foreach(auto const &item, actions) {
        actionStrings << QString("%1\x1f%2\x1f%3")
                         .arg(static_cast<ActionItem*>(item)->getTitle(),
                              static_cast<ActionItem*>(item)->getCommand(),
                              static_cast<ActionItem*>(item)->getDisableOn());
    }
    iUtil->setSettingsValue("gen/actions", actionStrings.join(action_sep));
}

void Terminal::scrollBackBufferFwd(int lines)
{
    if(iUseAltScreenBuffer || lines<=0)
        return;

    iBackBufferScrollPos -= lines;
    if(iBackBufferScrollPos < 0)
        iBackBufferScrollPos = 0;

    if (!iSelection.isNull())
        emit selectionChanged();
    if (iRenderer) {
        iRenderer->setShowBufferScrollIndicator(iBackBufferScrollPos != 0);
        iRenderer->redraw();
    }
}

void Terminal::scrollBackBufferBack(int lines)
{
    if (iUseAltScreenBuffer || lines<=0)
        return;

    iBackBufferScrollPos += lines;
    if (iBackBufferScrollPos > iBackBuffer.size())
        iBackBufferScrollPos = iBackBuffer.size();

    if (!iSelection.isNull())
        emit selectionChanged();
    if (iRenderer) {
        iRenderer->setShowBufferScrollIndicator(iBackBufferScrollPos != 0);
        iRenderer->redraw();
    }
}

void Terminal::resetBackBufferScrollPos()
{
    if(iBackBufferScrollPos==0 && iSelection.isNull())
        return;

    iBackBufferScrollPos = 0;
    clearSelection();

    if (iRenderer) {
        iRenderer->setShowBufferScrollIndicator(false);
        iRenderer->redraw();
    }
}

void Terminal::copySelectionToClipboard()
{
    if (selection().isNull())
        return;

    QGuiApplication::clipboard()->setText(selectedText());
}

QString Terminal::selectedText()
{
    if (iSelection.isNull())
        return QString();

    QString text;
    const int lastRow = qMin(iSelection.bottom(), buffer().size());
    for (int row = iSelection.top(); row <= lastRow; ++row) {
        if (row != iSelection.top())
            text += '\n';
        const auto &rows = row <= 0 ? iBackBuffer : buffer();
        const int index = row <= 0 ? rows.size() + row - 1 : row - 1;
        if (index < 0 || index >= rows.size())
            continue;
        const auto &line = rows.at(index);
        const int first = row == iSelection.top() ? iSelection.left() - 1 : 0;
        const int last = row == iSelection.bottom() ? iSelection.right() : iTermSize.width();
        for (int i = first; i < qMin(last, line.size()); ++i)
            text += line.at(i).c;
    }
    return text;
}

bool Terminal::selectToken(QPoint cell)
{
    if (cell.x() < 1 || cell.x() > iTermSize.width() ||
        cell.y() < 1 || cell.y() > iTermSize.height())
        return false;

    const int row = cell.y() - 1 - (iUseAltScreenBuffer ? 0 : iBackBufferScrollPos);
    const auto &rows = row < 0 ? iBackBuffer : buffer();
    const int index = row < 0 ? rows.size() + row : row;
    if (index < 0 || index >= rows.size())
        return false;

    const auto &line = rows.at(index);
    const int width = qMin(line.size(), iTermSize.width());
    auto inToken = [&](int x) {
        return x >= 0 && x < width && line.at(x).c.isPrint() && !line.at(x).c.isSpace();
    };
    int left = cell.x() - 1;
    int right = left;
    if (!inToken(left))
        return false;
    while (inToken(left - 1))
        --left;
    while (inToken(right + 1))
        ++right;
    setSelection(QPoint(left + 1, cell.y()), QPoint(right + 1, cell.y()));
    return true;
}

static bool cellBefore(QPoint a, QPoint b)
{
    return a.y() < b.y() || (a.y() == b.y() && a.x() < b.x());
}

QPoint Terminal::selectionCell(QPoint cell) const
{
    return QPoint(qBound(1, cell.x(), qMax(1, iTermSize.width())),
                  qBound(1, cell.y(), qMax(1, iTermSize.height())) - iBackBufferScrollPos);
}

void Terminal::setSelection(QPoint start, QPoint end)
{
    start = selectionCell(start);
    end = selectionCell(end);
    if (cellBefore(end, start))
        qSwap(start, end);
    iSelection = QRect(start, end);
    emit selectionChanged();
    if (iRenderer)
        iRenderer->redraw();
}

void Terminal::moveSelectionEnd(bool start, QPoint cell)
{
    if (iSelection.isNull())
        return;
    cell = selectionCell(cell);
    if (start)
        iSelection.setTopLeft(cellBefore(iSelection.bottomRight(), cell) ? iSelection.bottomRight() : cell);
    else
        iSelection.setBottomRight(cellBefore(cell, iSelection.topLeft()) ? iSelection.topLeft() : cell);
    emit selectionChanged();
    if (iRenderer)
        iRenderer->redraw();
}

void Terminal::extendSelection(QPoint cell)
{
    moveSelectionEnd(cellBefore(selectionCell(cell), iSelection.topLeft()), cell);
}

void Terminal::scrollSelectionView(int rows)
{
    if (rows > 0)
        scrollBackBufferBack(rows);
    else if (rows < 0)
        scrollBackBufferFwd(-rows);
}

void Terminal::clearSelection()
{
    if (iSelection.isNull())
        return;

    iSelection = QRect();
    emit selectionChanged();

    if (iUtil)
        iUtil->selectionFinished();
    if (iRenderer)
        iRenderer->redraw();
}

QRect Terminal::selection()
{
    return iSelection.translated(0, iBackBufferScrollPos);
}
