#pragma once

/**
 * @file StatusModel.h
 * @brief Declares the Model for data-update status.
 */

#include <QDateTime>
#include <QObject>
#include <QString>

/**
 * @brief Stores loading, error, and last-successful-update state.
 */
class StatusModel : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool loading READ loading NOTIFY statusChanged)
    Q_PROPERTY(bool hasError READ hasError NOTIFY statusChanged)
    Q_PROPERTY(QString message READ message NOTIFY statusChanged)
    Q_PROPERTY(QDateTime lastUpdated READ lastUpdated NOTIFY statusChanged)

public:
    /**
     * @brief Creates an idle status Model.
     * @param parent The QObject parent.
     */
    explicit StatusModel(QObject* parent = nullptr);

    /**
     * @brief Checks whether an update is in progress.
     * @return True while loading.
     */
    [[nodiscard]] bool loading() const;

    /**
     * @brief Checks whether the last update failed.
     * @return True when the last result was an error.
     */
    [[nodiscard]] bool hasError() const;

    /**
     * @brief Gets the latest status message.
     * @return The message.
     */
    [[nodiscard]] QString message() const;

    /**
     * @brief Gets the time of the last successful update.
     * @return The local date and time, or an invalid value if none succeeded.
     */
    [[nodiscard]] QDateTime lastUpdated() const;   // Time of the last successful update

    /**
     * @brief Marks the Model as loading.
     */
    void setLoading();

    /**
     * @brief Stores an update result and ends the loading state.
     * @param ok True if the update succeeded.
     * @param message The update result message.
     */
    void setResult(bool ok, const QString& message);

signals:
    /** @brief Emitted when any exposed status value changes. */
    void statusChanged();

private:
    bool loading_ = false;
    bool hasError_ = false;
    QString message_;
    QDateTime lastUpdated_;
};
