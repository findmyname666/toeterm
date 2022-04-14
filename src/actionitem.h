#ifndef ACTIONITEM_H
#define ACTIONITEM_H

#include <QObject>

class ActionItem : public QObject
{
    Q_OBJECT
public:
    explicit ActionItem(QString newTitle, QString newCommand, QString newDisableOn, QObject *parent = nullptr);

    Q_PROPERTY(QString title READ getTitle WRITE setTitle NOTIFY titleChanged)
    Q_PROPERTY(QString command READ getCommand WRITE setCommand NOTIFY commandChanged)
    Q_PROPERTY(QString disableOn READ getDisableOn WRITE setDisableOn NOTIFY disableOnChanged)

    QString getTitle(), getCommand(), getDisableOn();
    void setTitle(QString newTitle), setCommand(QString newCommand), setDisableOn(QString newDisableOn);

private:
    QString title, command, disableOn;


signals:
    void titleChanged(QString);
    void commandChanged(QString);
    void disableOnChanged(QString);
};

#endif // ACTIONITEM_H
