/**
 * @file StatusModel.cpp
 * @brief Implements data-update status state.
 */

#include "model/StatusModel.h"

StatusModel::StatusModel(QObject* parent)
    : QObject(parent)
{
}

bool StatusModel::loading() const
{
    return loading_;
}

bool StatusModel::hasError() const
{
    return hasError_;
}

QString StatusModel::message() const
{
    return message_;
}

QDateTime StatusModel::lastUpdated() const
{
    return lastUpdated_;
}

void StatusModel::setLoading()
{
    if (loading_)
        return;
    loading_ = true;
    emit statusChanged();
}

void StatusModel::setResult(bool ok, const QString& message)
{
    loading_ = false;
    hasError_ = !ok;
    message_ = message;
    if (ok)
        lastUpdated_ = QDateTime::currentDateTime();
    emit statusChanged();
}
