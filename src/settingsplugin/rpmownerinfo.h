#ifndef RPMOWNERINFO_H
#define RPMOWNERINFO_H

#include <QObject>

QT_BEGIN_NAMESPACE
class QProcess;
QT_END_NAMESPACE

class RpmOwnerInfo : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString filePath READ filePath WRITE setFilePath NOTIFY filePathChanged)
    Q_PROPERTY(QString ownerRpm READ ownerRpm NOTIFY ownerRpmChanged)
public:
    explicit RpmOwnerInfo(QObject *parent = 0);
    ~RpmOwnerInfo();

    QString filePath() const;
    void setFilePath(const QString &filePath);
    QString ownerRpm() const;

signals:
    void filePathChanged();
    void ownerRpmChanged();

private:
    QString m_filePath;
    QString m_ownerRpm;
    QProcess *m_process;
};

#endif
