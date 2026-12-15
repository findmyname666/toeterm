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

#include <sailfishapp.h>

#include "qplatformdefs.h"

#include <QtGui>
#include <QtQml>
#include <QGuiApplication>
#include <QQuickView>

extern "C" {
#include <pty.h>
#include <stdlib.h>
#include <unistd.h>
#include <pwd.h>
#include <sys/types.h>
}

#include "ptyiface.h"
#include "terminal.h"
#include "textrender.h"
#include "util.h"
#include "keyloader.h"

void defaultSettings(QSettings* settings);
void copyFileFromResources(QString from, QString to);
void printVersionString();
void printHelpText();

int main(int argc, char *argv[])
{
    if(argc > 1) {
        if(!strcmp("--help", argv[1])) {
            printVersionString();
            printf("\n");
            printHelpText();
            exit(0);
        }
        if(!strcmp("--version", argv[1])) {
            printVersionString();
            exit(0);
        }
    }

    QSettings *settings = new QSettings(QDir::homePath()+"/.config/ToeTerm/settings.ini", QSettings::IniFormat);
    defaultSettings(settings);

    // Fork the child process before creating QGuiApplication
    int socketM;
    int pid = forkpty(&socketM,nullptr,nullptr,nullptr);

    if( pid == -1 ) {
        perror("forkpty");
        return EXIT_FAILURE;
    }
    else if(pid == 0) {
        setenv("TERM", settings->value("terminal/envVarTERM").toByteArray(), 1);
        setenv("COLORTERM", settings->value("terminal/envVarCOLORTERM").toByteArray(), 1);

        QString execCmd;

        // If -e ... was given, start it or fail.
        for(int i = 0; i < argc; i++) {
            if(!strcmp(argv[i], "-e")) {
                if(i == (argc - 1)) {
                    fprintf(stderr, "String expected after '-e', got nothing\n");
                    exit(1);
                }
                execCmd = QString(argv[i+1]);
                if(!QFile::exists(execCmd)) {
                    fprintf(stderr, "Error: command '%s' not found\n", execCmd.toUtf8().constData());
                    exit(1);
                }
            }
        }

        // If not, see if the execCmd is set
        if(execCmd.isEmpty()) {
            execCmd = settings->value("gen/execCmd").toString();
            if(!execCmd.isEmpty() && !QFile::exists(execCmd)) {
                fprintf(stderr, "Warning: '%s' (gen/execCmd) not found\n", execCmd.toUtf8().constData());
            }
        }

        delete settings; // don't need 'em here

        // If not, or ir doesn't exist, execute default shell
        if(execCmd.isEmpty() || !QFile::exists(execCmd)) {

            // Execute the user's default shell
            passwd *pwdstruct = getpwuid(getuid());
            execCmd = QString(pwdstruct->pw_shell);

            // If the default shell nor gen/execCmd is not found,
            // and users is nemo/defaultuser, fallback to /etc/shells
            if(!QFile::exists(execCmd) && pwdstruct->pw_uid == 100000) {

                // Make sure the login shell would have the user to login for security.
                // This still makes recovery from broken shell possible.
                if(execCmd.contains("nologin")
                        || execCmd.contains("shutdown")
                        || execCmd.contains("false")
                        || execCmd.contains("sync")
                        || execCmd.contains("halt")) {
                    fprintf(stderr, "Error: login is disabled\n");
                    exit(1);
                }

                fprintf(stderr, "Warning: default shell '%s' not found\n", execCmd.toUtf8().constData());
                QFile shells("/etc/shells");
                shells.open(QFile::ReadOnly);
                if(shells.isOpen()) {
                    QString shell;
                    while(!(shell = shells.readLine().trimmed()).isEmpty()) {
                        if(shell != "/" && QFile::exists(shell)) {
                            execCmd = QString(shell);
                            fprintf(stderr, "Warning: using '%s' instead\n", shell.toUtf8().constData());
                            break;
                        }
                    }
                }
                else {
                    fprintf(stderr, "Warning: could not open /etc/shells\n");
                    fprintf(stderr, "Warning: Trying /bin/sh blindly\n");
                    execCmd = QString("/bin/sh");
                }

                if(!QFile::exists(execCmd)) {
                    fprintf(stderr, "Error: could not find a shell to launch\n");
                    exit(1);
                }
            }
            // Maybe use login shell parameter: -l, --login or none.
            // Mind the space before the parameter.
            if(QFile::exists(execCmd)) {
                static const QString pNone = "";
                static const QString pShort = " -l";
                static const QString pLong = " --login";
                static const QMap<QString, QString> loginArgs {
                    { "tcsh", pShort },
                    { "bash", pLong  },
                    { "dash", pLong  },
                    { "fish", pLong  },
                    { "zsh",  pLong  }
                };

                QString loginParam = loginArgs.value(execCmd.split("/").last(), pNone);

                if(loginParam != pNone) {
                    execCmd.append(loginParam);
                }
            }
            else {
                fprintf(stderr, "Error: default shell not found\n");
                exit(1);
            }
        }

        QStringList execParts = execCmd.split(' ', QString::SkipEmptyParts);
        if(execParts.length()==0)
            exit(0);

        char **ptrs = static_cast<char **>(malloc(sizeof(char *) * static_cast<unsigned int>(execParts.length()+1)));
        for(int i=0; i<execParts.length(); i++) {
            const QByteArray data = execParts.at(i).toLatin1();
            const unsigned int length = static_cast<unsigned int>(data.length());

            ptrs[i] = new char[length+1];
            memcpy(ptrs[i], data, length);
            ptrs[i][length] = 0;
        }
        ptrs[execParts.length()] = nullptr;

        execvp(ptrs[0], ptrs);

        perror("execvp");
        _exit(127);
    }

    QGuiApplication *app = SailfishApp::application(argc, argv);
    QQuickView *view = SailfishApp::createView();

    QQuickWindow::setDefaultAlphaBuffer(true);

    QScreen* sc = app->primaryScreen();
    if(sc){
    sc->setOrientationUpdateMask(Qt::PrimaryOrientation
                                 | Qt::LandscapeOrientation
                                 | Qt::PortraitOrientation
                                 | Qt::InvertedLandscapeOrientation
                                 | Qt::InvertedPortraitOrientation);
    }

    qmlRegisterType<TextRender>("TextRender",1,0,"TextRender");

    Terminal term;
    Util util(settings, APP_VERSION);
    term.setUtil(&util);
    QString startupErrorMsg;

    // Copy the default config files to the config dir, if they don't already exist.
    copyFileFromResources(":/data/Default.colors", util.configPath()+"/Default.colors");
    copyFileFromResources(":/data/Solarized_Dark.colors", util.configPath()+"/Solarized_Dark.colors");
    copyFileFromResources(":/data/Solarized_Dark_Alternative.colors", util.configPath()+"/Solarized_Dark_Alternative.colors");
    copyFileFromResources(":/data/Solarized_Light.colors", util.configPath()+"/Solarized_Light.colors");
    copyFileFromResources(":/data/Slate_Dark.colors", util.configPath()+"/Slate_Dark.colors");
    copyFileFromResources(":/data/Slate_Warm.colors", util.configPath()+"/Slate_Warm.colors");

    // Assume every language comes with the "extra" (F1...F12) flavor.
    QStringList layouts;
    layouts << "english" << "russian" << "finnish" << "french" << "german" << "qwertz";
    foreach(const QString &layout, layouts) {
        copyFileFromResources(QString(":/data/%1.layout").arg(layout), QString(util.configPath()+"/%1.layout").arg(layout));
        copyFileFromResources(QString(":/data/%1_extra.layout").arg(layout), QString(util.configPath()+"/%1_extra.layout").arg(layout));
    }

    KeyLoader keyLoader;
    keyLoader.setUtil(&util);
    bool ret = keyLoader.loadLayout( settings->value("ui/keyboardLayout").toString() );
    if(!ret) {
        // on failure, try to load the default one (english) directly from resources
        startupErrorMsg = "There was an error loading the keyboard layout. Using the default one instead.";
        settings->setValue("ui/keyboardLayout", "english");
        ret = keyLoader.loadLayout(":/data/english.layout");
        if(!ret)
            fprintf(stderr, "failure loading keyboard layout\n");
    }

    keyLoader.getAvailableLayouts();
    keyLoader.loadDisabledLayouts();

    QQmlContext *context = view->rootContext();
    context->setContextProperty( "term", &term );
    context->setContextProperty( "util", &util );
    context->setContextProperty( "keyLoader", &keyLoader );

    view->setSource(QUrl("qrc:/qml/Main.qml"));

    QObject *root = view->rootObject();
    if(!root) {
        fprintf(stderr, "no root object from qqmlcontext\n");
        exit(1);
    }

    QObject* win = root->findChild<QObject*>("window");

    if(!startupErrorMsg.isEmpty())
        QMetaObject::invokeMethod(win, "showErrorMessage", Qt::QueuedConnection, Q_ARG(QVariant, startupErrorMsg));

    TextRender *tr = root->findChild<TextRender*>("textrender");
    tr->setUtil(&util);
    tr->setTerminal(&term);
    term.setRenderer(tr);
    util.setTerm(&term);
    util.setRenderer(tr);

    tr->loadColorScheme(settings->value("ui/colorScheme").toString());

    QObject::connect(&term,SIGNAL(displayBufferChanged()),win,SLOT(displayBufferChanged()));
    QObject::connect(view->engine(),SIGNAL(quit()),app,SLOT(quit()));

    PtyIFace ptyiface(pid, socketM, &term,
                       settings->value("terminal/charset").toString());

    if (ptyiface.failed()) {
        fprintf(stderr, "pty failure\n");
        return EXIT_FAILURE;
    }

    context->setContextProperty( "ptyiface", &ptyiface );

    view->showFullScreen();

    util.updateSwipeLock(false);
    util.updateSwipeLock(true);

    return app->exec();
}

void defaultSettings(QSettings* settings)
{
    // ASCII 30 (0x1E) Record Separator between actions
    // ASCII 31 (0x1F) Unit Separator between title and command in action

    static const char* const defaultActions =                                                              // Disable action, if
            // Action name          // Command line                                                 // window title matches
            "Show disk usage"       "\x1F" "df -h /home /run/media/defaultuser/* /\\n"              "\x1F"         "\x1E"
            "Show memory usage"     "\x1F" "cat /proc/meminfo | head -16\\n"                        "\x1F"         "\x1E"
            "Show CPU hogs"         "\x1F" "ps -e -o pid,%cpu,%mem,cmd --sort=-%cpu | head -n 6\\n" "\x1F"         "\x1E"
            "Resume screen"         "\x1F" "screen -Dr\\n"                                          "\x1F" "irssi" "\x1E"
            "Detach tmux"           "\x1F" "\\x02" "d"                                             "\x1F" "irssi" "\x1E"
            "Change window title"   "\x1F" "printf '\\!033]2;ToeNails\\a'\\n"                       "\x1F"         "\x1E"
            "Edit settings.ini"     "\x1F" "nano ~/.config/ToeTerm/settings.ini\\n"                 "\x1F"         "\x1E"
            "Restart mpris-proxy"   "\x1F" "systemctl --user restart mpris-proxy\\n"                "\x1F";

    static const QMap<QString,QVariant> defaults {

        { "gen/actions", defaultActions },
        { "gen/backgroundBellNotify", true },
        { "gen/execCmd", "" },
        { "gen/grabUrlsFromBackbuffer", false },
        { "gen/visualBell", true },

        { "gestures/panDownCommand", "\\e[5~" },
        { "gestures/panDownTitle", "Page Up" },
        { "gestures/panLeftCommand", "\\e\\e[C" },
        { "gestures/panLeftTitle", "Alt-Right" },
        { "gestures/panRightCommand", "\\e\\e[D" },
        { "gestures/panRightTitle", "Alt-Left" },
        { "gestures/panUpCommand", "\\e[6~" },
        { "gestures/panUpTitle", "Page Down" },

        { "state/createdByVersion", APP_VERSION },

        { "terminal/charset", "UTF-8" },
        { "terminal/envVarCOLORTERM", "truecolor" },
        { "terminal/envVarTERM", "xterm-256color" },

        { "ui/allowedOrientations", 15 }, // Orientation.All
        { "ui/allowSwipe", "auto" },   // "true", "false", "auto"
        { "ui/colorScheme", "Default" },
        { "ui/disabledKeyboardLayouts", "" },
        { "ui/dockLineviewToTop", false },
        { "ui/dragMode", "scroll" },  // "gestures, "scroll", "select" ("off" would also be ok)
        { "ui/fontFamily", "monospace" },
        { "ui/fontSize", 11 }, // TODO: make this relative to screen size
        { "ui/doubleTapSelect", false },
        { "ui/copyOnSelection", false },
        { "ui/keyboardFadeOutDelay", 4000 },
        { "ui/keyboardLayout", "english" }, // lowercase
        { "ui/keyPressFeedback", true },
        { "ui/maxFontSize", 35 }, // TODO: make this relative to screen size
        { "ui/showBackground", false },
        { "ui/showExtraLinesFromCursor", 2 },
        { "ui/specialKeys", false },
        { "ui/vkbShowMethod", "move" },  // "fade", "move", "off"
    };

    auto item = defaults.constBegin();
    while(item != defaults.constEnd()){
        if(!settings->contains(item.key())) {
            settings->setValue(item.key(), item.value());
        }
        item++;
    }

    // Replace the exact old preset while preserving any user-edited actions.
    const QString actions = settings->value("gen/actions").toString();
    QStringList entries = actions.split(QChar(0x1e));
    const int oldDetach = entries.indexOf(QStringLiteral("Detach screen\x1f" "\\x01d\x1f" "irssi"));
    if (oldDetach >= 0) {
        entries[oldDetach] = QStringLiteral("Detach tmux\x1f" "\\x02" "d\x1f" "irssi");
        settings->setValue("gen/actions", entries.join(QChar(0x1e)));
    }
}

void copyFileFromResources(QString from, QString to)
{
    if (QFile::exists(to))
        return;

    QFile source(from);
    QSaveFile destination(to);
    if (!QDir().mkpath(QFileInfo(to).absolutePath()) ||
        !source.open(QIODevice::ReadOnly) || !destination.open(QIODevice::WriteOnly)) {
        fprintf(stderr, "failed to open default config for copying\n");
        return;
    }
    const QByteArray contents = source.readAll();
    if (source.error() != QFileDevice::NoError ||
        destination.write(contents) != contents.size() || !destination.commit()) {
        fprintf(stderr, "failed to copy default config from resources\n");
    }
}

void printVersionString() {
    printf("ToeTerm " APP_VERSION "\n");
}

void printHelpText() {
    printf( "Feature-rich terminal application for Sailfish OS.\n"
            "Usage: \n"
            "  toeterm [--help|--version]\n"
            "  toeterm [-e <cmd> [<params>]]\n"
            "\n"
            "Options:\n"
            "  --help         Display text and exit\n"
            "  --version      Print version and exit\n"
            "  -e <cmd> [<params ...>]\n"
            "                 Start ToeTerm and run the specified\n"
            "                 command or shell. Fallbacks to default shell.\n"
            "\n"
            "The first parameter of '-e' is the binary or script to\n"
            "run, and any following arguments are passed to it.\n"
            "This overrides the gen/execCmd setting value.\n"
            "\n"
            "If no arguments are given, ToeTerm start and runs\n"
            "the default shell of the user.\n");
}


