#include "actionitem.h"

ActionItem::ActionItem(QString newTitle, QString newCommand, QString newDisableOn, QObject *parent) : QObject(parent)
{
    title = newTitle;
    command = newCommand;
    disableOn = newDisableOn;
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

QString ActionItem::getDisableOn() {
    return disableOn;
}

void ActionItem::setDisableOn(QString newDisableOn) {
    disableOn = newDisableOn;
    emit titleChanged(disableOn);
}
