// SPDX-License-Identifier: GPL-3.0-or-later
// One column of the volume mixer in the Windows 10 look: the icon on top,
// a tall vertical slider with the value under it, the mute button, and
// the name of the device or app. Raye's own drawing.
import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.raye.settings

ColumnLayout {
    id: column

    property string title
    property string iconName
    property string iconFallback: "audio-volume-high"
    property int volume: 0
    property bool muted: false
    property bool input: false

    signal volumeMoved(int volume)
    signal muteClicked()

    width: 96
    spacing: Theme.s3

    Kirigami.Icon {
        Layout.alignment: Qt.AlignHCenter
        Layout.preferredWidth: 32
        Layout.preferredHeight: 32
        source: column.iconName
        fallback: column.iconFallback
    }
    Slider {
        objectName: "mixerSlider"
        Layout.alignment: Qt.AlignHCenter
        Layout.preferredHeight: 200
        orientation: Qt.Vertical
        from: 0; to: 100; stepSize: 1
        value: column.volume
        Accessible.name: i18nc("@label %1 is an app or a device", "Volume of %1", column.title)
        onMoved: column.volumeMoved(Math.round(value))
    }
    Text {
        Layout.alignment: Qt.AlignHCenter
        text: column.volume
        font: Theme.body
        color: Theme.textSecondary
        Accessible.ignored: true
    }
    SoundMuteButton {
        Layout.alignment: Qt.AlignHCenter
        muted: column.muted
        volume: column.volume
        input: column.input
        onClicked: column.muteClicked()
    }
    Text {
        Layout.fillWidth: true
        Layout.preferredWidth: column.width
        text: column.title
        font: Theme.caption
        color: Theme.text
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.Wrap
        maximumLineCount: 2
        elide: Text.ElideRight
    }
}
