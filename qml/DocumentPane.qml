// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
import QtQuick
import PPDF
import Perspicio.UI

// Área do documento: as páginas (PageView dentro de um Flickable), os indicadores de rolagem,
// a pesquisa flutuante e os estados "abrindo", "senha" e "erro".
// As páginas são sempre opacas: o vidro da janela só aparece em volta delas.
Item {
    id: pane

    property Document document: null
    property bool immersive: false                 // tela cheia
    property bool focusBlocked: false
    readonly property alias view: view
    readonly property alias searchBar: searchBar
    readonly property bool ready: document !== null && document.state === "ready"
    readonly property bool horizontalOverflow: flick.contentWidth > flick.width + 1

    signal contextMenuRequested(real x, real y)
    signal externalLinkRequested(string url)
    signal notify(string message)

    function focusView() {
        Qt.callLater(() => { if (!focusBlocked) flick.forceActiveFocus() })
    }

    // ---------- Trocar de documento (aba) guardando onde a leitura parou ----------
    property Document shown: null
    onDocumentChanged: {
        if (shown === document) return
        view.saveViewState()
        view.clearSelection()
        shown = document
        view.document = document
        restoreLater()
        focusView()
    }
    function restoreLater() { Qt.callLater(restorePosition) }
    function restorePosition() {
        if (!ready) return
        const p = view.restoredPosition()
        flick.contentX = Math.max(0, Math.min(p.x, flick.contentWidth - flick.width))
        flick.contentY = clampY(p.y)
    }
    Connections {
        target: pane.document
        function onStateChanged() { if (pane.ready) { pane.restoreLater(); pane.focusView() } }
        function onPageRequested(page) { pane.goToPage(page) }
    }

    // ---------- Navegação ----------
    function clampY(y) { return Math.max(0, Math.min(y, flick.contentHeight - flick.height)) }
    function clampX(x) { return Math.max(0, Math.min(x, flick.contentWidth - flick.width)) }
    function scrollTo(y) { scrollAnim.stop(); flick.cancelFlick(); flick.contentY = clampY(y) }
    function scrollSmooth(y) {
        flick.cancelFlick()
        scrollAnim.stop()
        scrollAnim.to = clampY(y)
        scrollAnim.start()
    }
    NumberAnimation {
        id: scrollAnim
        target: flick
        property: "contentY"
        duration: Theme.durationNav
        easing.type: Easing.OutCubic
    }

    function goToPage(page) {
        if (!ready) return
        page = Math.max(0, Math.min(page, document.pageCount - 1))
        scrollTo(view.pageTop(page))
        document.currentPage = page
    }
    function goToLocation(page, location) {
        if (!ready) return
        if (location.x === 0 && location.y === 0) { goToPage(page); return }
        const p = view.locationPosition(page, location)
        scrollTo(p.y - 16)
        if (p.x < flick.contentX || p.x > flick.contentX + flick.width)
            flick.contentX = clampX(p.x - 24)
    }
    function revealRect(page, rect) {
        if (!ready) return
        const r = view.pageRectToContent(page, rect)
        if (r.height === 0 && r.width === 0) { goToPage(page); return }
        if (r.y < flick.contentY + 8 || r.y + r.height > flick.contentY + flick.height - 8)
            scrollTo(r.y - flick.height / 3)
        if (r.x < flick.contentX || r.x + r.width > flick.contentX + flick.width)
            flick.contentX = clampX(r.x - flick.width / 3)
    }
    function nextPage() { if (ready) goToPage(document.currentPage + 1) }
    function previousPage() {
        if (!ready) return
        // Se o topo da página atual não está à vista, volta para ele primeiro
        const top = view.pageTop(document.currentPage)
        if (flick.contentY > top + 4) scrollTo(top)
        else goToPage(document.currentPage - 1)
    }
    function scrollBy(dy) { scrollSmooth((scrollAnim.running ? scrollAnim.to : flick.contentY) + dy) }
    function scrollPage(direction) { scrollBy(direction * (flick.height - 48)) }
    function scrollHorizontal(dx) { flick.contentX = clampX(flick.contentX + dx) }
    function home() { scrollTo(0) }
    function end() { scrollTo(flick.contentHeight) }

    // Zoom mantendo o mesmo ponto do documento sob o mouse (ou no centro)
    function applyZoom(change, point) {
        if (!ready) return
        const p = point !== undefined ? point : Qt.point(flick.width / 2, flick.height / 3)
        const anchor = view.anchorAt(Qt.point(flick.contentX + p.x, flick.contentY + p.y))
        change()
        const pos = view.anchorPosition(anchor)
        flick.contentX = clampX(pos.x - p.x)
        flick.contentY = clampY(pos.y - p.y)
    }
    readonly property var zoomSteps: [0.25, 0.33, 0.5, 0.67, 0.75, 0.9, 1.0, 1.1, 1.25, 1.5, 1.75, 2.0, 2.5, 3.0, 4.0]
    function zoomStep(direction, point) {
        if (!ready) return
        const z = document.zoom
        let target = z
        if (direction > 0) {
            target = zoomSteps[zoomSteps.length - 1]
            for (const s of zoomSteps) if (s > z + 0.005) { target = s; break }
        } else {
            target = zoomSteps[0]
            for (let i = zoomSteps.length - 1; i >= 0; --i) if (zoomSteps[i] < z - 0.005) { target = zoomSteps[i]; break }
        }
        applyZoom(() => { document.zoom = target }, point)
    }
    function setZoom(z) { applyZoom(() => { document.zoom = z }) }
    function setZoomMode(mode) { applyZoom(() => { document.zoomMode = mode }) }
    function rotate(quarterTurns) {
        if (!ready) return
        const page = document.currentPage
        document.rotateBy(quarterTurns)
        goToPage(page)
    }

    // ---------- Páginas ----------
    Flickable {
        id: flick
        anchors.fill: parent
        visible: pane.ready
        clip: true
        contentWidth: view.contentWidth
        contentHeight: view.contentHeight
        boundsBehavior: Flickable.StopAtBounds
        flickableDirection: Flickable.AutoFlickIfNeeded
        pixelAligned: true
        focus: true
        activeFocusOnTab: true
        Accessible.role: Accessible.Document
        Accessible.name: pane.document ? pane.document.fileName : ""

        PageView {
            id: view
            width: Math.max(contentWidth, 1)
            height: Math.max(contentHeight, 1)
            viewport: Qt.rect(flick.contentX, flick.contentY, flick.width, flick.height)
            pageMargin: pane.immersive ? 24 : 16
            selectionColor: Qt.rgba(Theme.accent.r, Theme.accent.g, Theme.accent.b, 0.35)
            searchColor: Qt.rgba(1.0, 0.78, 0.0, 0.40)
            currentSearchColor: Qt.rgba(1.0, 0.55, 0.0, 0.60)
            borderColor: pane.immersive ? Qt.rgba(1, 1, 1, 0.10) : Theme.border

            onContextMenuRequested: position => {
                const p = view.mapToItem(pane, position.x, position.y)
                pane.contextMenuRequested(p.x, p.y)
            }
            onNavigateRequested: (page, location) => pane.goToLocation(page, location)
            onExternalLinkRequested: url => pane.externalLinkRequested(url)
            onZoomRequested: (steps, point) => {
                const p = view.mapToItem(flick, point.x, point.y)
                pane.zoomStep(steps > 0 ? 1 : -1, p)
            }
            onAutoScrollRequested: dy => { flick.contentY = pane.clampY(flick.contentY + dy) }
            onScrollRequested: position => {
                flick.contentX = pane.clampX(position.x)
                flick.contentY = pane.clampY(position.y)
            }
            onCopied: characters => pane.notify(characters === 0 ? qsTr("Nenhum texto para copiar.")
                                                                 : qsTr("Texto copiado."))
        }
    }

    ScrollTrack {
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.right: parent.right
        anchors.bottomMargin: hTrack.visible ? 12 : 0
        width: 14
        visible: pane.ready && needed
        size: flick.visibleArea.heightRatio
        position: size < 1 ? flick.visibleArea.yPosition / (1 - size) : 0
        onMoved: position => flick.contentY = position * (flick.contentHeight - flick.height)
    }
    ScrollTrack {
        id: hTrack
        horizontal: true
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.rightMargin: 12
        height: 14
        visible: pane.ready && needed
        size: flick.visibleArea.widthRatio
        position: size < 1 ? flick.visibleArea.xPosition / (1 - size) : 0
        onMoved: position => flick.contentX = position * (flick.contentWidth - flick.width)
    }

    // ---------- Pesquisa ----------
    SearchBar {
        id: searchBar
        anchors.top: parent.top
        anchors.right: parent.right
        anchors.topMargin: 8
        anchors.rightMargin: 18
        document: pane.document
        onClosed: pane.focusView()
    }
    Connections {
        target: pane.document ? pane.document.search : null
        function onRevealRequested(page, rect) { pane.revealRect(page, rect) }
    }

    // ---------- Estados ----------
    Text {
        anchors.centerIn: parent
        visible: pane.document !== null && pane.document.state === "loading" && loadingDelay.passed
        text: qsTr("Abrindo…")
        color: pane.immersive ? Theme.subtextOnDark : Theme.subtext
        font.pixelSize: Theme.fontBody
        Timer {
            id: loadingDelay
            property bool passed: false
            interval: 300
            running: pane.document !== null && pane.document.state === "loading"
            onRunningChanged: if (running) passed = false
            onTriggered: passed = true
        }
    }

    PasswordPrompt {
        anchors.fill: parent
        visible: pane.document !== null && pane.document.state === "password"
        document: visible ? pane.document : null
    }

    EmptyState {
        anchors.fill: parent
        visible: pane.document !== null && pane.document.state === "error"
        error: true
        onDark: pane.immersive
        iconSource: "qrc:/ppdf/icons/ppdf.svg"
        title: qsTr("Não foi possível abrir o documento")
        message: pane.document ? pane.document.errorMessage : ""
    }
}
