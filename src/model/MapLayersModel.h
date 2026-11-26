#pragma once

/**
 * @file MapLayersModel.h
 * @brief Declares the Model for map-layer visibility state.
 */

#include <QObject>

/**
 * @brief Stores visibility settings for optional map layers.
 */
class MapLayersModel : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool trafficVisible READ trafficVisible NOTIFY trafficVisibleChanged)

public:
    /**
     * @brief Creates a map-layer Model.
     * @param parent The QObject parent.
     */
    explicit MapLayersModel(QObject* parent = nullptr);

    /**
     * @brief Checks whether the traffic layer is visible.
     * @return True when the traffic layer is visible.
     */
    [[nodiscard]] bool trafficVisible() const;

    /**
     * @brief Sets traffic-layer visibility.
     * @param visible Whether to show the traffic layer.
     */
    void setTrafficVisible(bool visible);

signals:
    /** @brief Emitted when traffic-layer visibility changes. */
    void trafficVisibleChanged();

private:
    bool trafficVisible_ = true;
};
