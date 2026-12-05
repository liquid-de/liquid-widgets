// SPDX-License-Identifier: GPL-3.0-or-later
// Liquid Weather: a square, iOS-style weather widget. The place, the temperature and today's
// condition with its high and low; or, with "Show the next days" on in Liquid Settings, the next
// four days under it. Only the background follows the sky; text and icons are always white.
import QtQuick
import QtQuick.Effects
import QtQuick.Layouts
import org.kde.plasma.plasmoid
import org.kde.plasma.core as PlasmaCore
import org.kde.kirigami as Kirigami
import org.kde.liquidweather

PlasmoidItem {
    id: root

    Plasmoid.backgroundHints: PlasmaCore.Types.NoBackground
    preferredRepresentation: fullRepresentation

    WeatherModel {
        id: weather
    }

    // SF Pro (LiquidDE's font) has no Semibold, which iOS uses here: Medium is the closest.
    readonly property int labelWeight: Font.Medium

    function degrees(value) {
        return weather.ready ? i18nc("temperature", "%1°", value) : "--°";
    }

    // Right-click → Change Location… (and Configure) open the Weather page in Liquid Settings.
    PlasmaCore.Action {
        id: changeLocationAction
        text: i18n("Change Location…")
        icon.name: "mark-location"
        onTriggered: weather.openSettings("widgets/weather")
    }
    PlasmaCore.Action {
        id: configureAction
        text: i18n("Weather Widget Settings…")
        icon.name: "configure"
        onTriggered: weather.openSettings("widgets/weather")
    }
    Plasmoid.contextualActions: [changeLocationAction]
    Component.onCompleted: Plasmoid.setInternalAction("configure", configureAction)

    fullRepresentation: Item {
        Layout.minimumWidth: 150
        Layout.minimumHeight: 150
        Layout.preferredWidth: 170
        Layout.preferredHeight: 170

        SkyBackground {
            id: card
            // Always square, however the widget is resized.
            width: Math.min(parent.width, parent.height) - 12
            height: width
            anchors.centerIn: parent
            sky: weather.sky
            layer.enabled: true
            layer.effect: MultiEffect {
                shadowEnabled: true
                shadowColor: Qt.rgba(0, 0, 0, 0.35)
                shadowBlur: 0.6
                shadowVerticalOffset: 2
            }
        }

        Item {
            id: content
            anchors.fill: card
            anchors.margins: 14 * k
            // Sizes below are for the default 158 px card and grow with it.
            readonly property real k: card.width / 158

            // --- Today: place, temperature, then condition and high/low at the bottom ---
            ColumnLayout {
                anchors.fill: parent
                visible: !weather.showForecast || !weather.hasLocation
                spacing: 0

                Text {
                    Layout.fillWidth: true
                    text: weather.hasLocation ? weather.locationName : i18n("Weather")
                    color: "white"
                    font.pixelSize: 15 * content.k
                    font.weight: root.labelWeight
                    elide: Text.ElideRight
                }
                Text {
                    Layout.topMargin: -5 * content.k
                    text: root.degrees(weather.temperature)
                    color: "white"
                    font.pixelSize: 40 * content.k
                    font.weight: Font.Light
                }
                Item {
                    Layout.fillHeight: true
                }

                // No place chosen yet.
                Text {
                    visible: !weather.hasLocation
                    Layout.fillWidth: true
                    text: i18n("Choose a location…")
                    color: "white"
                    font.pixelSize: 13 * content.k
                    font.weight: root.labelWeight
                    wrapMode: Text.WordWrap
                    MouseArea {
                        anchors.fill: parent
                        anchors.margins: -4
                        cursorShape: Qt.PointingHandCursor
                        onClicked: weather.openSettings("widgets/weather")
                    }
                }

                Kirigami.Icon {
                    visible: weather.hasLocation && weather.ready
                    Layout.preferredWidth: 16 * content.k
                    Layout.preferredHeight: 16 * content.k
                    Layout.bottomMargin: 3 * content.k
                    source: weather.iconName
                    isMask: true
                    color: "white"
                }
                Text {
                    visible: weather.hasLocation
                    Layout.fillWidth: true
                    text: weather.ready ? weather.condition
                        : weather.loading ? i18n("Updating…")
                        : i18n("Can't get the weather")
                    color: "white"
                    font.pixelSize: 13 * content.k
                    font.weight: root.labelWeight
                    elide: Text.ElideRight
                }
                Text {
                    visible: weather.hasLocation && weather.ready
                    Layout.fillWidth: true
                    text: i18nc("today's high and low", "H:%1 L:%2", root.degrees(weather.high), root.degrees(weather.low))
                    color: "white"
                    font.pixelSize: 13 * content.k
                    font.weight: root.labelWeight
                    elide: Text.ElideRight
                }
            }

            // --- With the next days: today in a compact header, then a row per day ---
            ColumnLayout {
                anchors.fill: parent
                visible: weather.showForecast && weather.hasLocation
                spacing: 0

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 4 * content.k
                    Text {
                        Layout.fillWidth: true
                        text: weather.locationName
                        color: "white"
                        font.pixelSize: 13 * content.k
                        font.weight: root.labelWeight
                        elide: Text.ElideRight
                    }
                    Kirigami.Icon {
                        visible: weather.ready
                        Layout.preferredWidth: 14 * content.k
                        Layout.preferredHeight: 14 * content.k
                        source: weather.iconName
                        isMask: true
                        color: "white"
                    }
                }
                RowLayout {
                    Layout.fillWidth: true
                    Layout.topMargin: -3 * content.k
                    spacing: 4 * content.k
                    Text {
                        Layout.fillWidth: true
                        text: root.degrees(weather.temperature)
                        color: "white"
                        font.pixelSize: 30 * content.k
                        font.weight: Font.Light
                    }
                    ColumnLayout {
                        visible: weather.ready
                        spacing: 0
                        Text {
                            Layout.alignment: Qt.AlignRight
                            text: i18nc("today's high", "H:%1", root.degrees(weather.high))
                            color: "white"
                            font.pixelSize: 11 * content.k
                            font.weight: root.labelWeight
                        }
                        Text {
                            Layout.alignment: Qt.AlignRight
                            text: i18nc("today's low", "L:%1", root.degrees(weather.low))
                            color: "white"
                            font.pixelSize: 11 * content.k
                            font.weight: root.labelWeight
                        }
                    }
                }
                Item {
                    Layout.fillHeight: true
                }
                Text {
                    visible: !weather.ready
                    Layout.fillWidth: true
                    text: weather.loading ? i18n("Updating…") : i18n("Can't get the weather")
                    color: "white"
                    font.pixelSize: 12 * content.k
                    font.weight: root.labelWeight
                    elide: Text.ElideRight
                }
                Repeater {
                    model: weather.days
                    delegate: RowLayout {
                        id: dayRow
                        required property var modelData
                        Layout.fillWidth: true
                        Layout.preferredHeight: 19 * content.k
                        spacing: 0
                        Text {
                            Layout.preferredWidth: 38 * content.k
                            text: dayRow.modelData.day
                            color: "white"
                            font.pixelSize: 13 * content.k
                            font.weight: root.labelWeight
                            elide: Text.ElideRight
                        }
                        Kirigami.Icon {
                            Layout.preferredWidth: 15 * content.k
                            Layout.preferredHeight: 15 * content.k
                            source: dayRow.modelData.iconName
                            isMask: true
                            color: "white"
                        }
                        Text {
                            Layout.fillWidth: true
                            horizontalAlignment: Text.AlignRight
                            text: dayRow.modelData.low
                            color: Qt.rgba(1, 1, 1, 0.6)
                            font.pixelSize: 13 * content.k
                            font.weight: root.labelWeight
                        }
                        Text {
                            Layout.preferredWidth: 34 * content.k
                            horizontalAlignment: Text.AlignRight
                            text: i18nc("temperature", "%1°", dayRow.modelData.high)
                            color: "white"
                            font.pixelSize: 13 * content.k
                            font.weight: root.labelWeight
                        }
                    }
                }
            }
        }
    }
}
