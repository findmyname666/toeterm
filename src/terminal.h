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
*/#ifndef TERMINAL_H
#define TERMINAL_H

#include <QtCore>
#include <sailfishapp.h>
#include <QColor>
#include "actionitem.h"

class TextRender;
class PtyIFace;
class Util;
class QQuickView;

// Keep palette references in the buffer so a scheme change recolors old output.
struct TerminalColor {
    explicit TerminalColor(int index = 0) : paletteIndex(index) {}
    TerminalColor(const QColor &color) : paletteIndex(-1), rgb(color) {}

    bool operator==(const TerminalColor &other) const {
        return paletteIndex == other.paletteIndex && rgb == other.rgb;
    }

    int paletteIndex;
    QColor rgb;
};

enum TerminalPaletteIndex {
    DefaultBackground = 256,
    DefaultForeground,
    BorderColor
};

struct TermChar {
    QChar c;
    TerminalColor fgColor;
    TerminalColor bgColor;
    int attrib;
};

const int attribNone = 0;
const int attribBold = 1;
const int attribUnderline = 2;
const int attribNegative = 4;
const QByteArray multiCharEscapes("().*+-/%#");

struct TermAttribs {
    QPoint cursorPos;

    bool wrapAroundMode;
    bool originMode;

    TerminalColor currentFgColor;
    TerminalColor currentBgColor;
    int currentAttrib;
};

class Terminal : public QObject
{
    Q_OBJECT
public:
    explicit Terminal(QObject *parent = nullptr);
    virtual ~Terminal() {}
    void setRenderer(TextRender* tr);
    void setPtyIFace(PtyIFace* pty);
    void setUtil(Util* util) { iUtil = util; }

    void insertInBuffer(const QString& chars);

    QPoint cursorPos();
    void setCursorPos(QPoint pos);
    bool showCursor();

    Q_INVOKABLE QSize termSize() { return iTermSize; }
    void setTermSize(QSize size);

    QList<QList<TermChar> >& buffer();
    QList<QList<TermChar> >& backBuffer() { return iBackBuffer; }

    QList<TermChar>& currentLine();

    Q_INVOKABLE void keyPress(int key, unsigned int modifiers);
    Q_INVOKABLE const QStringList printableLinesFromCursor(int lines, bool withEmptyLines);
    Q_INVOKABLE void putString(QString str, bool unEscape=false);

    Q_INVOKABLE QString clipboardText() const;
    Q_INVOKABLE bool preparePaste(const QString &text);
    Q_INVOKABLE void finishPaste(bool accepted);
    Q_INVOKABLE void copySelectionToClipboard();
    QString selectedText();
    Q_INVOKABLE const QStringList grabURLsFromBuffer();

    Q_INVOKABLE QList<QObject *> getActions();
    Q_INVOKABLE void addAction(QString newTitle, QString newCommand, QString newDisableOn);
    Q_INVOKABLE void updateAction(int index, QString newTitle, QString newCommand, QString newDisableOn);
    Q_INVOKABLE void deleteAction(int index);

    void scrollBackBufferFwd(int lines);
    void scrollBackBufferBack(int lines);
    int backBufferScrollPos() { return iBackBufferScrollPos; }
    void resetBackBufferScrollPos();

    bool selectToken(QPoint cell);
    void setSelection(QPoint start, QPoint end);
    QRect selection();
    Q_INVOKABLE void clearSelection();
    Q_PROPERTY(QRect visibleSelection READ selection NOTIFY selectionChanged)
    Q_INVOKABLE void moveSelectionEnd(bool start, QPoint cell);
    Q_INVOKABLE void extendSelection(QPoint cell);
    Q_INVOKABLE void scrollSelectionView(int rows);

    TermChar zeroChar;

    const TerminalColor defaultFgColor{DefaultForeground};
    const TerminalColor defaultBgColor{DefaultBackground};

signals:
    void selectionChanged();
    void cursorPosChanged(QPoint newPos);
    void termSizeChanged(QSize newSize);
    void displayBufferChanged();

private:
    Q_DISABLE_COPY(Terminal)
    static const char ch_ESC = 0x1B; //escape
    static const int maxScrollBackLines = 300;

    void insertAtCursor(QChar c, bool overwriteMode=true, bool advanceCursor=true);
    void eraseLineAtCursor(int from=-1, int to=-1);
    void clearAll(bool wholeBuffer=false);
    void ansiSequence(const QString& seq);
    void oscSequence(const QString& seq);
    void escControlChar(const QString& seq);
    void scrollBack(int lines, int insertAt=-1);
    void scrollFwd(int lines, int removeAt=-1);
    void resetTerminal();
    void restoreAttributes(const TermAttribs &saved);
    void resetTabs();
    QPoint selectionCell(QPoint viewportCell) const;

    TextRender* iRenderer;
    PtyIFace* iPtyIFace;
    Util* iUtil;

    QList<QList<TermChar> > iBuffer;
    QList<QList<TermChar> > iAltBuffer;
    QList<QList<TermChar> > iBackBuffer;
    QList<QList<int> > iTabStops;

    QSize iTermSize;
    bool iEmitCursorChangeSignal;

    bool iShowCursor;
    bool iUseAltScreenBuffer;
    bool iAppCursorKeys;
    bool iReplaceMode;
    bool iNewLineMode;

    int iMarginTop;
    int iMarginBottom;

    int iBackBufferScrollPos;

    TermAttribs iTermAttribs;
    TermAttribs iTermAttribs_saved;
    TermAttribs iTermAttribs_saved_alt;

    QString escSeq;
    bool sequenceTooLong = false;
    bool pendingOscTerminator = false;
    int escape;
    // Live screen starts at row 1. History rows are numbered 0, -1, ...
    QRect iSelection;

    // ASCII 30 (0x1E) Record Separator - separates actions
    // ASCII 31 (0x1F) Unit Separator - separates title and command
    QChar action_sep = 30;
    QChar field_sep = 31;

    void saveActions(QList<QObject*> actions);
};

#endif // TERMINAL_H
