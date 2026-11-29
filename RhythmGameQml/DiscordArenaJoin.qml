import QtQuick
import QtQuick.Controls
import RhythmGameQml

Item {
    id: root

    required property var session
    required property var showBrowser
    required property Item currentScreen
    required property bool stackBusy
    required property bool playing

    property string pendingRoom: ""
    property Item inviteBrowser: null
    property bool confirmJoin: false
    property bool leavingRoom: false

    function receive(roomId: string): void {
        if (roomId === pendingRoom)
            return;
        if (roomId === session.roomId) {
            pendingRoom = "";
            confirmDialog.close();
            passwordDialog.close();
            return;
        }
        pendingRoom = roomId;
        inviteBrowser = null;
        confirmJoin = playing;
        passwordDialog.close();
        Qt.callLater(advance);
    }

    function advance(): void {
        if (!pendingRoom || stackBusy || playing || session.admissionPending)
            return;
        if (pendingRoom === session.roomId) {
            pendingRoom = "";
            confirmDialog.close();
            return;
        }
        if (leavingRoom && session.roomId)
            return;
        leavingRoom = false;
        if (confirmJoin || session.roomId) {
            confirmDialog.open();
            return;
        }
        if (!inviteBrowser) {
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

    onPlayingChanged: {
        if (playing && pendingRoom) {
            confirmJoin = true;
            confirmDialog.close();
        }
        Qt.callLater(advance);
    }
    onStackBusyChanged: Qt.callLater(advance)
    onCurrentScreenChanged: {
        if (passwordDialog.visible && currentScreen !== inviteBrowser)
            passwordDialog.close();
        Qt.callLater(advance);
    }

    Connections {
        target: root.session
        function onDirectoryReadyChanged(): void { Qt.callLater(root.advance); }
        function onStateChanged(): void { Qt.callLater(root.advance); }
        function onRoomChanged(): void { Qt.callLater(root.advance); }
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
            passwordDialog.roomId = roomId;
            passwordDialog.title = qsTr("Join %1").arg(roomName);
            password.clear();
            passwordDialog.open();
        }
    }

    Dialog {
        id: confirmDialog
        anchors.centerIn: parent
        modal: true
        title: root.session.roomId ? qsTr("Leave this Arena room and join your friend?") : qsTr("Join your friend’s Arena room?")
        standardButtons: Dialog.Yes | Dialog.Cancel
        onRejected: root.pendingRoom = ""
        onAccepted: {
            if (!root.pendingRoom || root.pendingRoom === root.session.roomId || root.playing)
                return;
            root.confirmJoin = false;
            if (root.session.roomId) {
                root.leavingRoom = true;
                root.session.leaveRoom();
            }
            Qt.callLater(root.advance);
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
