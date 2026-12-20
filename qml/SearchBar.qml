// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
import QtQuick
import QtQuick.Layouts
import PPDF
import Perspicio.UI

// Pesquisa (Ctrl+F): painel flutuante no canto do documento, como no Textus. Procura enquanto
// digita, no documento todo, ignorando maiúsculas/minúsculas e acentos. Enter = próxima,
// Shift+Enter = anterior, Esc fecha.
GlassPanel {
    id: bar

    property Document document: null
    property bool shown: false
    signal closed()

    readonly property var search: document ? document.search : null

    function open() {
        shown = true
        field.forceActiveFocus()
        field.selectAll()
        if (field.text !== "") apply()
    }
    function close() {
        shown = false
        typing.stop()
        if (search) search.clear()
        closed()
    }
    function apply() {
        typing.stop()
        if (search && document) search.setQuery(field.text, document.currentPage)
    }
    function next(backward) {
        if (!search || field.text === "") return
        if (search.query !== field.text) { apply(); return }
        if (backward) search.previous(document.currentPage)
        else search.next(document.currentPage)
    }

    // Trocar de aba com a pesquisa aberta: procura no novo documento
    onDocumentChanged: if (shown) Qt.callLater(apply)

    Timer { id: typing; interval: 250; onTriggered: bar.apply() }

    implicitWidth: row.implicitWidth + 16
    implicitHeight: row.implicitHeight + 12
    width: implicitWidth
    height: implicitHeight
    radius: height / 2
    visible: opacity > 0
    opacity: shown ? 1 : 0
    Behavior on opacity { NumberAnimation { duration: Theme.durationFade } }

    RowLayout {
        id: row
        anchors.centerIn: parent
        spacing: Theme.toolbarSpacing

        SearchField {
            id: field
            Layout.preferredWidth: Theme.searchWidth + 60
            placeholderText: qsTr("Localizar no documento")
            onTextChanged: typing.restart()
            Keys.onPressed: event => {
                if (event.key === Qt.Key_Escape) {
                    bar.close()
                    event.accepted = true
                } else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
                    bar.next(event.modifiers & Qt.ShiftModifier)
                    event.accepted = true
                }
            }
        }
        Text {
            Layout.minimumWidth: 92
            horizontalAlignment: Text.AlignHCenter
            visible: field.text.trim() !== ""
            text: {
                const s = bar.search
                if (!s || s.query === "") return typing.running ? "" : ""
                const n = v => Number(v).toLocaleString(Qt.locale(), "f", 0)
                if (s.count === 0) return s.busy ? qsTr("Procurando…") : qsTr("Nada encontrado")
                const total = n(s.count) + (s.busy ? "+" : "")
                return s.currentIndex >= 0 ? qsTr("%1 de %2").arg(n(s.currentIndex + 1)).arg(total) : total
            }
            color: Theme.subtext
            font.pixelSize: Theme.fontSmall
        }
        ToolbarButton {
            glyph: "↑"
            accessibleName: qsTr("Ocorrência anterior")
            enabled: field.text !== ""
            onClicked: bar.next(true)
        }
        ToolbarButton {
            glyph: "↓"
            accessibleName: qsTr("Próxima ocorrência")
            enabled: field.text !== ""
            onClicked: bar.next(false)
        }
        ToolbarButton {
            glyph: "×"
            accessibleName: qsTr("Fechar pesquisa")
            onClicked: bar.close()
        }
    }
}
