// SPDX-License-Identifier: GPL-3.0-or-later
// Stand-in for the module of raye-account: what the pages under test read,
// and a service that answers a signed-out call as the real one does.
pragma Singleton
import QtQuick

QtObject {
    property bool loaded: true
    property bool signedIn: false
    property string displayName: ""
    property string email: ""
    property url picture
    property string profileMode: ""
    property url manageUrl: "https://account.example.org"
    property string error: ""
    property string stage: ""
    property bool devicesLoading: false
    property var devices: []
    property int deviceCalls: 0

    signal actionFailed(string action, string code)

    function refresh() {}
    function loadDevices() {
        deviceCalls++
        if (!signedIn)
            actionFailed("Devices", "signed_out")
    }
    function removeDevice(id) {}
}
