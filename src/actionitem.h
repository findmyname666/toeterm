#ifndef ACTIONITEM_H
#define ACTIONITEM_H

#include <QObject>

class ActionItem : public QObject
{
    Q_OBJECT
public:
    explicit ActionItem(QString newTitle, QString newCommand, QObject *parent = nullptr);

    Q_PROPERTY(QString title READ getTitle WRITE setTitle NOTIFY titleChanged)
    Q_PROPERTY(QString command READ getCommand WRITE setCommand NOTIFY commandChanged)

    QString getTitle(), getCommand();
    void setTitle(QString newTitle), setCommand(QString newCommand);

private:
    QString title, command;


signals:
    void titleChanged(QString);
    void commandChanged(QString);
};

#endif // ACTIONITEM_H
