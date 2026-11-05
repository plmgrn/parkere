#pragma once

#include <QDateTime>
#include <QObject>
#include <QString>

// Loading and error state of the data update.
class StatusModel : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool loading READ loading NOTIFY statusChanged)
    Q_PROPERTY(bool hasError READ hasError NOTIFY statusChanged)
    Q_PROPERTY(QString message READ message NOTIFY statusChanged)
    Q_PROPERTY(QDateTime lastUpdated READ lastUpdated NOTIFY statusChanged)

public:
    explicit StatusModel(QObject* parent = nullptr);

    bool loading() const;
    bool hasError() const;
    QString message() const;
    QDateTime lastUpdated() const;   // Time of the last successful update

    // Used by the Controller
    void setLoading();
    void setResult(bool ok, const QString& message);

signals:
    void statusChanged();

private:
    bool loading_ = false;
    bool hasError_ = false;
    QString message_;
    QDateTime lastUpdated_;
};
