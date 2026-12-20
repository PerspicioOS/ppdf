// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
import QtQuick
import QtQuick.Layouts
import PPDF
import Perspicio.UI

// Documento protegido por senha: pede a senha ali mesmo, na área do documento (sem janela
// extra). A senha não é guardada em lugar nenhum.
Item {
    id: prompt

    property Document document: null

    onVisibleChanged: if (visible) { field.text = ""; Qt.callLater(() => field.forceActiveFocus()) }

    function submit() {
        if (!document || field.text === "") return
        const pw = field.text
        field.text = ""
        document.unlock(pw)
        if (document && document.state === "password") field.forceActiveFocus()
    }

    ColumnLayout {
        anchors.centerIn: parent
        width: Math.min(prompt.width - 48, 360)
        spacing: 10

        Image {
            Layout.alignment: Qt.AlignHCenter
            Layout.bottomMargin: 8
            source: "image://icon/object-locked"
            sourceSize: Qt.size(64, 64)
            opacity: 0.9
        }
        Text {
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            text: qsTr("Documento protegido")
            color: Theme.text
            font.pixelSize: Theme.fontTitle
            font.weight: Font.DemiBold
        }
        Text {
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            text: prompt.document ? qsTr("Digite a senha para abrir «%1».").arg(prompt.document.fileName) : ""
            color: Theme.subtext
            font.pixelSize: Theme.fontBody
            wrapMode: Text.Wrap
        }
        GlassTextField {
            id: field
            Layout.fillWidth: true
            Layout.topMargin: 6
            echoMode: TextInput.Password
            placeholderText: qsTr("Senha")
            Accessible.name: qsTr("Senha do documento")
            onAccepted: prompt.submit()
        }
        Text {
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            visible: prompt.document !== null && prompt.document.passwordRejected
            text: qsTr("Senha incorreta. Tente de novo.")
            color: Theme.danger
            font.pixelSize: Theme.fontSmall
        }
        PillButton {
            Layout.alignment: Qt.AlignHCenter
            Layout.topMargin: 4
            primary: true
            text: qsTr("Abrir")
            enabled: field.text !== ""
            opacity: enabled ? 1 : Theme.opacityDisabledButton
            onClicked: prompt.submit()
        }
    }
}
