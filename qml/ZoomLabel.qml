// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
import QtQuick
import Perspicio.UI

// Porcentagem do zoom na barra; clicar abre o menu de zoom. Mesmo formato do ZoomLabel do
// Iris (botão de barra mais largo).
Rectangle {
    id: label

    property real zoom: 1
    signal clicked()

    implicitWidth: 58
    implicitHeight: Theme.toolbarButtonSize
    radius: Theme.itemRadius
    color: tap.pressed ? Theme.selected : (hover.hovered ? Theme.hover : "transparent")
    opacity: enabled ? 1.0 : Theme.opacityDisabledButton
    activeFocusOnTab: true
    Accessible.role: Accessible.Button
    Accessible.name: qsTr("Zoom: %1%. Abrir opções de zoom").arg(Math.round(zoom * 100))
    Accessible.onPressAction: clicked()
    Keys.onPressed: event => {
        if (event.key === Qt.Key_Space || event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
            label.clicked()
            event.accepted = true
        }
    }

    Text {
        anchors.centerIn: parent
        text: Math.round(label.zoom * 100) + "%"
        color: Theme.text
        font.pixelSize: Theme.fontSmall
    }
    HoverHandler { id: hover; cursorShape: Qt.PointingHandCursor }
    TapHandler { id: tap; onTapped: label.clicked() }
    FocusRing { shown: label.activeFocus; radius: label.radius + 3 }
}
