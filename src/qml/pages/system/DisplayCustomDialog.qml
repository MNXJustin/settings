// SPDX-License-Identifier: GPL-3.0-or-later
// A resolution and a refresh rate the screen does not list. It is applied
// like any other change: the keep dialog gives 15 seconds to go back.
import QtQuick
import QtQuick.Layouts
import org.raye.settings

ContentDialog {
    id: dialog

    // a DisplayConfig
    required property var config

    readonly property int typedWidth: parseInt(widthField.text)
    readonly property int typedHeight: parseInt(heightField.text)
    readonly property real typedRate: parseFloat(rateField.text.replace(",", "."))
    readonly property bool usable: typedWidth >= 320 && typedWidth <= 16384
                                   && typedHeight >= 200 && typedHeight <= 16384
                                   && typedRate >= 1 && typedRate <= 1000

    title: i18nc("@title:window", "Custom resolution")
    text: i18nc("@info", "Use a resolution or refresh rate your screen does not list. You will have 15 seconds to keep it.")
    primaryText: i18nc("@action:button", "Apply")
    primaryEnabled: usable

    function start() {
        const current = config.currentSize
        widthField.text = current.width > 0 ? current.width : "1920"
        heightField.text = current.height > 0 ? current.height : "1080"
        rateField.text = "60"
        open()
    }

    onOpened: widthField.forceActiveFocus()
    onAccepted: config.addCustomMode(typedWidth, typedHeight, typedRate)

    TextField {
        id: widthField
        Layout.fillWidth: true
        placeholderText: i18nc("@label", "Width in pixels")
        inputMethodHints: Qt.ImhDigitsOnly
        maximumLength: 5
    }
    TextField {
        id: heightField
        Layout.fillWidth: true
        placeholderText: i18nc("@label", "Height in pixels")
        inputMethodHints: Qt.ImhDigitsOnly
        maximumLength: 5
    }
    TextField {
        id: rateField
        Layout.fillWidth: true
        placeholderText: i18nc("@label", "Refresh rate in Hz")
        maximumLength: 7
    }
}
