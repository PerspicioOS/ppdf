// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
pragma ComponentBehavior: Bound
import QtQuick
import PPDF
import Perspicio.UI

// Painel lateral retrátil (F9): miniaturas das páginas ou sumário do documento.
// Mesma barra lateral do Fine (Perspicio UI): cabeçalho com o nome do app, itens de 38 px.
Sidebar {
    id: side

    property Document document: null
    signal pageRequested(int page)
    signal locationRequested(int page, point location)

    title: "PPDF"
    readonly property bool outlineMode: Settings.sidebarMode === "outline"
    readonly property bool ready: document !== null && document.state === "ready"

    SidebarItem {
        text: qsTr("Miniaturas")
        iconSource: "image://icon/view-preview"
        current: !side.outlineMode
        onClicked: Settings.sidebarMode = "thumbnails"
    }
    SidebarItem {
        text: qsTr("Sumário")
        iconSource: "image://icon/view-table-of-contents-ltr"
        current: side.outlineMode
        onClicked: Settings.sidebarMode = "outline"
    }
    Item { width: 1; height: 6 }
    Separator { width: parent.width; opacity: 0.6 }

    // Área das listas (ocupa o resto da barra)
    Item {
        id: area
        width: parent.width
        height: side.height - Theme.toolbarHeight - y - 10
        clip: true

        // ---------- Miniaturas ----------
        ListView {
            id: thumbs
            anchors.fill: parent
            anchors.topMargin: 6
            visible: !side.outlineMode && side.ready
            model: side.ready ? side.document.pageCount : 0
            cacheBuffer: 360
            boundsBehavior: Flickable.StopAtBounds
            reuseItems: true
            readonly property int current: side.document ? side.document.currentPage : 0
            onCurrentChanged: keepVisible()
            onVisibleChanged: if (visible) Qt.callLater(() => positionViewAtIndex(current, ListView.Center))
            function keepVisible() {
                if (!visible || moving || dragging) return
                const top = current * 172
                if (top < contentY || top + 172 > contentY + height)
                    positionViewAtIndex(current, ListView.Contain)
            }

            delegate: Rectangle {
                id: cell
                required property int index
                width: ListView.view.width
                height: 172
                radius: Theme.itemRadius
                readonly property bool current: cell.index === thumbs.current
                color: current ? Theme.selected : (cellHover.hovered ? Theme.hover : "transparent")
                Accessible.role: Accessible.Button
                Accessible.name: qsTr("Página %1").arg(cell.index + 1)

                ThumbnailItem {
                    anchors.top: parent.top
                    anchors.topMargin: 10
                    anchors.horizontalCenter: parent.horizontalCenter
                    width: parent.width - 48
                    height: 132
                    document: side.document
                    page: cell.index
                    borderColor: Theme.border
                }
                Text {
                    anchors.bottom: parent.bottom
                    anchors.bottomMargin: 8
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: String(cell.index + 1)
                    color: cell.current ? Theme.text : Theme.subtext
                    font.pixelSize: Theme.fontCaption
                }
                HoverHandler { id: cellHover; cursorShape: Qt.PointingHandCursor }
                TapHandler { onTapped: side.pageRequested(cell.index) }
            }
        }
        ScrollTrack {
            anchors.top: thumbs.top
            anchors.bottom: thumbs.bottom
            anchors.right: parent.right
            anchors.rightMargin: -8
            width: 12
            visible: thumbs.visible && needed
            size: thumbs.visibleArea.heightRatio
            position: size < 1 ? thumbs.visibleArea.yPosition / (1 - size) : 0
            onMoved: position => thumbs.contentY = position * (thumbs.contentHeight - thumbs.height)
        }

        // ---------- Sumário ----------
        ListView {
            id: outline
            anchors.fill: parent
            anchors.topMargin: 6
            visible: side.outlineMode && side.ready && count > 0
            model: side.ready ? side.document.outline : null
            spacing: 2
            boundsBehavior: Flickable.StopAtBounds
            readonly property int currentRow: side.ready && count > 0
                ? side.document.outline.rowForPage(side.document.currentPage) : -1

            delegate: Item {
                id: entry
                required property int index
                required property string title
                required property int level
                required property int page
                required property point location
                required property bool hasChildren
                required property bool expanded
                width: ListView.view.width
                height: Theme.sidebarItemHeight

                SidebarItem {
                    x: Math.min(entry.level, 6) * 14
                    width: entry.width - x
                    text: entry.title
                    current: entry.index === outline.currentRow
                    rightMargin: 6
                    onClicked: side.locationRequested(entry.page, entry.location)
                    Accessible.name: qsTr("%1, página %2").arg(entry.title).arg(entry.page + 1)

                    Text {
                        height: Theme.sidebarItemHeight
                        verticalAlignment: Text.AlignVCenter
                        rightPadding: entry.hasChildren ? 2 : 4
                        text: String(entry.page + 1)
                        color: Theme.subtext
                        font.pixelSize: Theme.fontCaption
                    }
                    Rectangle {
                        visible: entry.hasChildren
                        y: (Theme.sidebarItemHeight - height) / 2
                        width: 22
                        height: 22
                        radius: Theme.menuItemRadius
                        color: toggleHover.hovered ? Theme.hover : "transparent"
                        Accessible.role: Accessible.Button
                        Accessible.name: entry.expanded ? qsTr("Recolher") : qsTr("Expandir")
                        Text {
                            anchors.centerIn: parent
                            text: "›"
                            rotation: entry.expanded ? 90 : 0
                            color: Theme.text
                            font.pixelSize: Theme.fontMenuArrow
                            Behavior on rotation { NumberAnimation { duration: Theme.durationPress } }
                        }
                        HoverHandler { id: toggleHover; cursorShape: Qt.PointingHandCursor }
                        TapHandler { onTapped: side.document.outline.toggle(entry.index) }
                    }
                }
            }
        }
        ScrollTrack {
            anchors.top: outline.top
            anchors.bottom: outline.bottom
            anchors.right: parent.right
            anchors.rightMargin: -8
            width: 12
            visible: outline.visible && needed
            size: outline.visibleArea.heightRatio
            position: size < 1 ? outline.visibleArea.yPosition / (1 - size) : 0
            onMoved: position => outline.contentY = position * (outline.contentHeight - outline.height)
        }

        Text {
            anchors.centerIn: parent
            width: parent.width - 20
            visible: side.outlineMode && side.ready && outline.count === 0
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
            text: qsTr("Este documento não tem sumário.")
            color: Theme.subtext
            font.pixelSize: Theme.fontBody
        }
    }
}
