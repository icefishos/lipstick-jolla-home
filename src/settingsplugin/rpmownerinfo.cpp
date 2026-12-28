#include "rpmownerinfo.h"

#include <QDebug>
#include <QProcess>

RpmOwnerInfo::RpmOwnerInfo(QObject *parent)
    : QObject(parent)
    , m_process(0)
{
}

RpmOwnerInfo::~RpmOwnerInfo()
{
}

QString RpmOwnerInfo::filePath() const
{
    return m_filePath;
}

QString RpmOwnerInfo::ownerRpm() const
{
    return m_ownerRpm;
}

void RpmOwnerInfo::setFilePath(const QString &filePath)
{
    if (m_filePath == filePath)
        return;
    m_filePath = filePath;

    if (!m_ownerRpm.isEmpty()) {
        m_ownerRpm = QString();
        emit ownerRpmChanged();
    }

    if (m_process) {
        m_process->close();
        delete m_process;
        m_process = 0;
    }

    QString program = "rpm";
    QStringList arguments = { "-q", "--queryformat=%{name}", "-f", filePath };
    m_process = new QProcess(this);
    connect(m_process, static_cast<void (QProcess::*)(int, QProcess::ExitStatus)>(&QProcess::finished), this,
            [this](int exitCode, QProcess::ExitStatus status) {
        m_process->deleteLater();
        if (exitCode != 0 || status == QProcess::CrashExit) {
            qWarning() << "Error executing rpm query" << status << exitCode;
        } else {
            QString name = QString::fromUtf8(m_process->readLine()).simplified();
            m_ownerRpm = name;
            emit ownerRpmChanged();
        }
        m_process = 0;
    });
    connect(m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        m_process->deleteLater();
        m_process = 0;
        qWarning() << "Unable to execute rpm query" << error;
    });
    m_process->start(program, arguments);
    emit filePathChanged();
}
