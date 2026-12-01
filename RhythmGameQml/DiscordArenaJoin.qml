import QtQuick
import QtQuick.Controls
import RhythmGameQml

Item {
    id: root

    required property var session
    required property var returnToMain
    required property var showBrowser
    required property Item arenaBrowser
    required property Item currentScreen
    required property bool stackBusy

    property string pendingRoom: ""
    property Item inviteBrowser: null
    property bool leavingRoom: false

    function receive(roomId: string): void {
        if (roomId === pendingRoom)
            return;
        if (roomId === session.roomId) {
            pendingRoom = "";
            passwordDialog.close();
            return;
        }
        pendingRoom = roomId;
        session.cancelAdmissionAwaitingLogin();
        inviteBrowser = null;
        passwordDialog.close();
        Qt.callLater(advance);
    }

    function advance(): void {
        if (!pendingRoom || stackBusy || session.admissionPending)
            return;
        if (pendingRoom === session.roomId) {
            pendingRoom = "";
            return;
        }
        if (session.roomId) {
            if (!leavingRoom && session.state === ArenaSession.InRoom) {
                leavingRoom = true;
                session.leaveRoom();
            }
            return;
        }
        if (!inviteBrowser) {
            returnToMain();
            // The old browser disconnects the session when Qt destroys it.
            if (arenaBrowser)
                return;
            inviteBrowser = showBrowser();
            if (!inviteBrowser) {
                pendingRoom = "";
                return;
            }
        }
        if (currentScreen !== inviteBrowser) {
            pendingRoom = "";
        } else if (session.state === ArenaSession.Browsing && session.directoryReady) {
            const roomId = pendingRoom;
            pendingRoom = "";
            session.joinInvitedRoom(roomId);
        }
    }

    onStackBusyChanged: Qt.callLater(advance)
    onArenaBrowserChanged: Qt.callLater(advance)
    onCurrentScreenChanged: {
        if (passwordDialog.visible && currentScreen !== inviteBrowser)
            passwordDialog.close();
        Qt.callLater(advance);
    }

    Connections {
        target: root.session
        function onDirectoryReadyChanged(): void { Qt.callLater(root.advance); }
        function onStateChanged(): void {
            if (root.session.state === ArenaSession.Reconnecting)
                root.leavingRoom = false;
            Qt.callLater(root.advance);
        }
        function onRoomChanged(): void {
            if (!root.session.roomId)
                root.leavingRoom = false;
            Qt.callLater(root.advance);
        }
        function onAdmissionPendingChanged(): void { Qt.callLater(root.advance); }
        function onActiveChanged(): void {
            if (!root.session.active && root.inviteBrowser)
                root.pendingRoom = "";
        }
        function onErrorChanged(): void {
            if (root.leavingRoom && root.session.errorCode) {
                root.leavingRoom = false;
                root.pendingRoom = "";
            }
        }
        function onInvitePasswordRequired(roomId: string, roomName: string): void {
            const browser = root.inviteBrowser;
            if (!browser || root.currentScreen !== browser)
                return;
            const openJoinDialog = Reflect.get(browser, "openJoinDialog");
            if (typeof openJoinDialog === "function") {
                openJoinDialog.call(browser, roomId, roomName, null);
                return;
            }
            passwordDialog.roomId = roomId;
            passwordDialog.title = qsTr("Join %1").arg(roomName);
            password.clear();
            passwordDialog.open();
        }
    }

    Dialog {
        id: passwordDialog
        property string roomId
        anchors.centerIn: parent
        modal: true
        standardButtons: Dialog.Ok | Dialog.Cancel
        contentItem: TextField {
            id: password
            placeholderText: qsTr("Room password")
            echoMode: TextInput.Password
            onAccepted: passwordDialog.accept()
        }
        onOpened: password.forceActiveFocus()
        onAccepted: root.session.joinRoom(roomId, password.text)
        onClosed: password.clear()
    }
}
