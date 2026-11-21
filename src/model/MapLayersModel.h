#pragma once

#include <QObject>

class MapLayersModel : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool trafficVisible READ trafficVisible NOTIFY trafficVisibleChanged)

public:
    explicit MapLayersModel(QObject* parent = nullptr);

    bool trafficVisible() const;
    void setTrafficVisible(bool visible);

signals:
    void trafficVisibleChanged();

private:
    bool trafficVisible_ = true;
};
