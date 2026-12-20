// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
import QtQuick
import QtQuick.Layouts
import PPDF
import Perspicio.UI

// "Página 12 de 340" na barra: o número é um campo; digitar outro e Enter vai direto para ele.
RowLayout {
    id: root

    property Document document: null
    signal pageRequested(int page)       // 0 = primeira
    signal finished()

    spacing: 6

    onDocumentChanged: field.text = document ? String(document.currentPage + 1) : ""

    function focusField() {
        field.forceActiveFocus()
        field.selectAll()
    }

    SearchField {
        id: field
        Layout.preferredWidth: Math.max(46, metrics.advanceWidth + 30)
        horizontalAlignment: TextInput.AlignHCenter
        leftPadding: 8
        rightPadding: 8
        inputMethodHints: Qt.ImhDigitsOnly
        validator: IntValidator { bottom: 1; top: root.document ? Math.max(1, root.document.pageCount) : 1 }
        Accessible.name: qsTr("Página atual")
        text: root.document ? String(root.document.currentPage + 1) : ""
        onActiveFocusChanged: if (activeFocus) selectAll()
        onAccepted: {
            const n = parseInt(text)
            if (!isNaN(n)) root.pageRequested(n - 1)
            root.finished()
        }
        Keys.onEscapePressed: {
            text = root.document ? String(root.document.currentPage + 1) : ""
            root.finished()
        }
        Connections {
            target: root.document
            function onCurrentPageChanged() {
                if (!field.activeFocus) field.text = String(root.document.currentPage + 1)
            }
        }
        TextMetrics {
            id: metrics
            font.pixelSize: Theme.fontSmall
            text: root.document ? String(root.document.pageCount) : "0"
        }
    }
    Text {
        text: root.document ? qsTr("de %1").arg(Number(root.document.pageCount).toLocaleString(Qt.locale(), "f", 0)) : ""
        color: Theme.subtext
        font.pixelSize: Theme.fontSmall
    }
}
