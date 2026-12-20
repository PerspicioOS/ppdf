// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS (origem: Textus)
pragma ComponentBehavior: Bound
import QtQuick
import PPDF
import Perspicio.UI

// Barra de abas (aparece com dois documentos ou mais), logo abaixo da barra superior.
// Mesmo desenho das abas do Textus e do Vox: altura de botão de barra (34), raio de item (10),
// atual = Theme.selected, mouse por cima = Theme.hover. Arrastar muda a ordem; botão do meio
// fecha; botão direito abre o menu da aba.
Item {
    id: strip

    property var tabs: []                       // Document
    property int currentIndex: 0
    signal activated(int index)
    signal closeRequested(int index)
    signal menuRequested(int index, real x, real y)
    signal moved(int from, int to)

    readonly property real tabWidth: tabs.length > 0
        ? Math.max(110, Math.min(220, (width - (tabs.length - 1) * 4) / tabs.length)) : 0
    readonly property real contentWidth: tabs.length * (tabWidth + 4)

    implicitHeight: Theme.toolbarButtonSize
    clip: true

    property real scroll: 0
    function revealCurrent() {
        const x = currentIndex * (tabWidth + 4)
        if (x < scroll) scroll = x
        else if (x + tabWidth > scroll + width) scroll = x + tabWidth - width
        scroll = Math.max(0, Math.min(scroll, contentWidth - width))
    }
    onCurrentIndexChanged: revealCurrent()
    onWidthChanged: revealCurrent()

    WheelHandler {
        onWheel: event => {
            const d = event.angleDelta.y !== 0 ? event.angleDelta.y : event.angleDelta.x
            strip.scroll = Math.max(0, Math.min(strip.contentWidth - strip.width, strip.scroll - d / 2))
        }
    }

    Row {
        x: -strip.scroll
        spacing: 4
        height: parent.height

        Repeater {
            model: strip.tabs
            delegate: Rectangle {
                id: tabButton
                required property var modelData
                required property int index
                readonly property bool current: tabButton.index === strip.currentIndex

                width: strip.tabWidth
                height: Theme.toolbarButtonSize
                radius: Theme.itemRadius
                color: current ? Theme.selected : (tabHover.hovered ? Theme.hover : "transparent")
                z: tabMouse.dragging ? 2 : 0

                activeFocusOnTab: true
                Accessible.role: Accessible.PageTab
                Accessible.name: tabButton.modelData ? tabButton.modelData.fileName : ""
                Accessible.selected: current
                Accessible.onPressAction: strip.activated(tabButton.index)
                Keys.onPressed: event => {
                    if (event.key === Qt.Key_Space || event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
                        strip.activated(tabButton.index)
                        event.accepted = true
                    }
                }

                Image {
                    id: icon
                    anchors.left: parent.left
                    anchors.leftMargin: 10
                    anchors.verticalCenter: parent.verticalCenter
                    width: 16
                    height: 16
                    sourceSize: Qt.size(32, 32)
                    source: "image://icon/application-pdf"
                    opacity: tabButton.current ? 1 : Theme.opacityControlIdle
                    asynchronous: true
                }

                Text {
                    anchors.left: icon.right
                    anchors.right: closeButton.left
                    anchors.leftMargin: 8
                    anchors.rightMargin: 4
                    anchors.verticalCenter: parent.verticalCenter
                    text: tabButton.modelData ? tabButton.modelData.fileName : ""
                    color: Theme.text
                    opacity: tabButton.current ? 1.0 : Theme.opacityControlIdle
                    font.pixelSize: Theme.fontSmall
                    elide: Text.ElideMiddle
                }

                Rectangle {
                    id: closeButton
                    anchors.right: parent.right
                    anchors.rightMargin: 6
                    anchors.verticalCenter: parent.verticalCenter
                    width: 22
                    height: 22
                    radius: Theme.menuItemRadius
                    color: closeHover.hovered ? Theme.hover : "transparent"
                    opacity: tabHover.hovered || tabButton.current ? 1 : 0
                    Accessible.role: Accessible.Button
                    Accessible.name: qsTr("Fechar aba")
                    Text {
                        anchors.centerIn: parent
                        text: "×"
                        color: Theme.text
                        font.pixelSize: Theme.fontLarge
                    }
                    HoverHandler { id: closeHover; cursorShape: Qt.PointingHandCursor }
                    TapHandler { onTapped: strip.closeRequested(tabButton.index) }
                }

                HoverHandler { id: tabHover }

                MouseArea {
                    id: tabMouse
                    anchors.fill: parent
                    anchors.rightMargin: 30
                    acceptedButtons: Qt.LeftButton | Qt.MiddleButton | Qt.RightButton
                    preventStealing: true
                    property real pressX: 0
                    property bool dragging: false

                    onPressed: mouse => {
                        pressX = mouse.x
                        dragging = false
                        if (mouse.button === Qt.LeftButton)
                            strip.activated(tabButton.index)
                    }
                    onPositionChanged: mouse => {
                        if (!(mouse.buttons & Qt.LeftButton))
                            return
                        const dx = mouse.x - pressX
                        if (!dragging && Math.abs(dx) > 8)
                            dragging = true
                        if (dragging)
                            tabButton.transform[0].x = dx
                    }
                    onReleased: mouse => {
                        if (dragging) {
                            const step = strip.tabWidth + 4
                            const shift = Math.round(tabButton.transform[0].x / step)
                            const to = Math.max(0, Math.min(strip.tabs.length - 1, tabButton.index + shift))
                            tabButton.transform[0].x = 0
                            dragging = false
                            if (to !== tabButton.index)
                                strip.moved(tabButton.index, to)
                            return
                        }
                        if (mouse.button === Qt.MiddleButton) {
                            strip.closeRequested(tabButton.index)
                        } else if (mouse.button === Qt.RightButton) {
                            const p = tabButton.mapToItem(strip, mouse.x, mouse.y)
                            strip.menuRequested(tabButton.index, p.x, p.y)
                        }
                    }
                }
                transform: [ Translate { x: 0 } ]
            }
        }
    }
}
