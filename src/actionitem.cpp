#include "actionitem.h"

ActionItem::ActionItem(QString newTitle, QString newCommand, QObject *parent) : QObject(parent)
{
    title = newTitle;
    command = newCommand;
}

QString ActionItem::getTitle() {
    return title;
}

void ActionItem::setTitle(QString newTitle) {
    title = newTitle;
    emit titleChanged(newTitle);
}

QString ActionItem::getCommand() {
    return command;
}

void ActionItem::setCommand(QString newCommand) {
    command = newCommand;
    emit commandChanged(newCommand);
}
