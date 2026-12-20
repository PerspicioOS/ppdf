// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import PPDF
import Perspicio.UI

// Janela do PPDF: painel lateral retrátil (miniaturas/sumário), barra superior compacta
// (documento, página, zoom, pesquisa, menu, botões de janela), abas (com dois documentos ou
// mais) e a área do documento, que ocupa o resto. Na tela cheia sobra só o documento e uma
// barra flutuante que some sozinha.
GlassWindow {
    id: win

    readonly property Document doc: Documents.current
    readonly property bool ready: doc !== null && doc.state === "ready"
    readonly property bool modalOpen: linkDialog.opened || clearDialog.opened || aboutDialog.opened
                                      || openDialog.visible || mainMenu.visible || contextMenu.visible
                                      || zoomMenu.visible || tabMenu.visible
    readonly property bool sidebarShown: Settings.sidebarVisible && !fullScreen && Documents.count > 0
    property bool wasMaximized: false

    visible: true
    width: 1100
    height: 760
    minimumWidth: 560
    minimumHeight: 380
    title: doc ? doc.fileName + " — PPDF" : "PPDF"
    frameColor: fullScreen ? Theme.immersiveBg : Theme.windowBg
    frameBorder: !fullScreen

    Component.onCompleted: pane.focusView()

    Connections {
        target: Documents
        function onOpened(d, restoredPage) {
            if (restoredPage > 0 && d === Documents.current)
                toast.show(qsTr("Continuando da página %1.").arg(restoredPage + 1))
        }
    }
    Connections {
        target: App
        function onNotify(message) { toast.show(message) }
    }

    // ---------- Ações ----------
    function openFiles() {
        openDialog.currentFolder = doc ? App.folderUrl(doc.filePath) : App.documentsUrl()
        openDialog.open()
    }
    function openRecent(path) {
        if (App.fileExists(path)) Documents.openFile(path)
        else { toast.show(qsTr("O arquivo não existe mais.")); Documents.removeRecent(path) }
    }
    function closeDocument(d) { if (d) Documents.closeDocument(d) }
    function printDocument() {
        if (!ready) return
        if (App.printing) { toast.show(qsTr("Aguarde o fim da impressão atual.")); return }
        App.print(doc)
        pane.focusView()
    }
    function setFullScreen(on) {
        if (on === fullScreen) return
        if (on) {
            wasMaximized = maximized
            showFullScreen()
        } else {
            if (wasMaximized) showMaximized(); else showNormal()
        }
        poke()
    }
    function toggleSidebar() { Settings.sidebarVisible = !Settings.sidebarVisible }
    function openSearch() { if (ready) pane.searchBar.open() }
    function goToPageField() { if (ready && !fullScreen) pageField.focusField() }
    function requestExternalLink(url) {
        if (!App.isAllowedLink(url)) {
            toast.show(qsTr("Link bloqueado: este tipo de endereço não é aberto pelo PPDF."))
            return
        }
        linkDialog.url = url
        linkDialog.danger = false
        linkDialog.openWith(qsTr("Abrir link externo?"),
                            qsTr("O documento quer abrir este endereço no navegador:\n%1").arg(url),
                            qsTr("Abrir link"))
    }

    // Barra flutuante da tela cheia: some com o mouse parado
    property bool idle: false
    function poke() { idle = false; idleTimer.restart() }
    Timer {
        id: idleTimer
        interval: 2200
        running: win.fullScreen
        onTriggered: if (!barHover.hovered) win.idle = true; else restart()
    }

    // ---------- Atalhos ----------
    component Action: Shortcut {
        enabled: !win.modalOpen
        context: Qt.WindowShortcut
    }
    component ViewAction: Shortcut {
        enabled: !win.modalOpen && win.ready
        context: Qt.WindowShortcut
    }
    Action { sequence: "Ctrl+O"; onActivated: win.openFiles() }
    Action { sequence: "Ctrl+W"; onActivated: win.closeDocument(win.doc) }
    Action { sequence: "Ctrl+Q"; onActivated: win.close() }
    ViewAction { sequence: "Ctrl+P"; onActivated: win.printDocument() }
    ViewAction { sequence: "Ctrl+F"; onActivated: win.openSearch() }
    ViewAction { sequences: ["F3"]; onActivated: pane.searchBar.shown ? pane.searchBar.next(false) : win.openSearch() }
    ViewAction { sequences: ["Shift+F3"]; onActivated: pane.searchBar.shown ? pane.searchBar.next(true) : win.openSearch() }
    ViewAction { sequence: "Ctrl+G"; onActivated: win.goToPageField() }
    ViewAction { sequences: ["Ctrl++", "Ctrl+=", "Ctrl+Shift++"]; onActivated: pane.zoomStep(1) }
    ViewAction { sequence: "Ctrl+-"; onActivated: pane.zoomStep(-1) }
    ViewAction { sequence: "Ctrl+0"; onActivated: pane.setZoomMode("page") }
    ViewAction { sequence: "Ctrl+1"; onActivated: pane.setZoom(1) }
    ViewAction { sequence: "Ctrl+2"; onActivated: pane.setZoomMode("width") }
    ViewAction { sequences: ["Ctrl+Left"]; onActivated: pane.rotate(-1) }
    ViewAction { sequences: ["Ctrl+Right"]; onActivated: pane.rotate(1) }
    ViewAction { sequence: "Ctrl+C"; onActivated: pane.view.copySelection() }
    ViewAction { sequence: "Ctrl+A"; onActivated: pane.view.selectAll() }
    ViewAction { sequences: ["PgDown", "Space"]; onActivated: pane.scrollPage(1) }
    ViewAction { sequences: ["PgUp", "Shift+Space"]; onActivated: pane.scrollPage(-1) }
    ViewAction { sequences: ["Down"]; onActivated: pane.scrollBy(60) }
    ViewAction { sequences: ["Up"]; onActivated: pane.scrollBy(-60) }
    ViewAction { sequences: ["Right"]; onActivated: pane.horizontalOverflow ? pane.scrollHorizontal(60) : pane.nextPage() }
    ViewAction { sequences: ["Left"]; onActivated: pane.horizontalOverflow ? pane.scrollHorizontal(-60) : pane.previousPage() }
    ViewAction { sequences: ["Home", "Ctrl+Home"]; onActivated: pane.home() }
    ViewAction { sequences: ["End", "Ctrl+End"]; onActivated: pane.end() }
    Action { sequence: "F9"; onActivated: win.toggleSidebar() }
    Action { sequence: "F11"; onActivated: win.setFullScreen(!win.fullScreen) }
    Action { sequences: ["Ctrl+Tab", "Ctrl+PgDown"]
             onActivated: if (Documents.count > 1) Documents.currentIndex = (Documents.currentIndex + 1) % Documents.count }
    Action { sequences: ["Ctrl+Shift+Tab", "Ctrl+Shift+Backtab", "Ctrl+PgUp"]
             onActivated: if (Documents.count > 1) Documents.currentIndex = (Documents.currentIndex - 1 + Documents.count) % Documents.count }
    Shortcut {
        sequence: "Escape"
        enabled: !win.modalOpen && (pane.searchBar.shown || win.fullScreen || pane.view.hasSelection)
        onActivated: {
            if (pane.searchBar.shown) pane.searchBar.close()
            else if (pane.view.hasSelection) pane.view.clearSelection()
            else win.setFullScreen(false)
        }
    }

    // ---------- Menus ----------
    component Entry: GlassMenuItem {}
    component Check: GlassMenuItem {
        property bool marked: false
        property string label
        text: (marked ? "✓   " : "      ") + label
    }

    GlassMenu {
        id: mainMenu
        onClosed: pane.focusView()
        Entry { text: qsTr("Abrir…"); onTriggered: win.openFiles() }
        GlassMenu {
            id: recentMenu
            title: qsTr("Abrir recente")
            enabled: Documents.recentFiles.length > 0
            Instantiator {
                model: Documents.recentFiles
                delegate: GlassMenuItem {
                    id: recentItem
                    required property var modelData
                    text: recentItem.modelData.name + "   ·   " + recentItem.modelData.folder
                    onTriggered: win.openRecent(recentItem.modelData.path)
                }
                onObjectAdded: (index, object) => recentMenu.insertItem(index, object)
                onObjectRemoved: (index, object) => recentMenu.removeItem(object)
            }
            GlassMenuSeparator {}
            Entry { text: qsTr("Limpar histórico…"); onTriggered: clearDialog.ask() }
        }
        GlassMenuSeparator {}
        Entry { text: qsTr("Imprimir…"); enabled: win.ready && !App.printing; onTriggered: win.printDocument() }
        Entry { text: qsTr("Localizar…"); enabled: win.ready; onTriggered: win.openSearch() }
        GlassMenuSeparator {}
        GlassMenu {
            title: qsTr("Exibir")
            enabled: win.ready
            Check { label: qsTr("Ajustar à largura"); marked: win.doc !== null && win.doc.zoomMode === "width"; onTriggered: pane.setZoomMode("width") }
            Check { label: qsTr("Ajustar à página"); marked: win.doc !== null && win.doc.zoomMode === "page"; onTriggered: pane.setZoomMode("page") }
            Check { label: qsTr("Tamanho real (100%)"); marked: win.doc !== null && win.doc.zoomMode === "custom" && Math.abs(win.doc.zoom - 1) < 0.001; onTriggered: pane.setZoom(1) }
            GlassMenuSeparator {}
            Entry { text: qsTr("Girar à esquerda"); onTriggered: pane.rotate(-1) }
            Entry { text: qsTr("Girar à direita"); onTriggered: pane.rotate(1) }
        }
        Entry { text: Settings.sidebarVisible ? qsTr("Esconder o painel lateral") : qsTr("Mostrar o painel lateral"); enabled: Documents.count > 0; onTriggered: win.toggleSidebar() }
        Entry { text: win.fullScreen ? qsTr("Sair da tela cheia") : qsTr("Tela cheia"); onTriggered: win.setFullScreen(!win.fullScreen) }
        GlassMenuSeparator {}
        Entry { text: qsTr("Abrir a pasta do arquivo"); enabled: win.doc !== null; onTriggered: App.openFolder(win.doc.filePath) }
        GlassMenu {
            title: qsTr("Preferências")
            Check { label: qsTr("Lembrar a última página lida"); marked: Settings.rememberPosition; onTriggered: Settings.rememberPosition = !Settings.rememberPosition }
            GlassMenuSeparator {}
            Check { label: qsTr("Abrir ajustado à largura"); marked: Settings.defaultZoom === "width"; onTriggered: Settings.defaultZoom = "width" }
            Check { label: qsTr("Abrir ajustado à página"); marked: Settings.defaultZoom === "page"; onTriggered: Settings.defaultZoom = "page" }
        }
        Entry { text: qsTr("Sobre o PPDF"); onTriggered: aboutDialog.open() }
        GlassMenuSeparator {}
        Entry { text: qsTr("Sair"); onTriggered: win.close() }
    }

    GlassMenu {
        id: zoomMenu
        onClosed: pane.focusView()
        Check { label: qsTr("Ajustar à largura"); marked: win.doc !== null && win.doc.zoomMode === "width"; onTriggered: pane.setZoomMode("width") }
        Check { label: qsTr("Ajustar à página"); marked: win.doc !== null && win.doc.zoomMode === "page"; onTriggered: pane.setZoomMode("page") }
        GlassMenuSeparator {}
        Repeater {
            model: [0.5, 0.75, 1.0, 1.25, 1.5, 2.0, 3.0, 4.0]
            delegate: GlassMenuItem {
                id: zoomItem
                required property real modelData
                text: (win.doc && win.doc.zoomMode === "custom" && Math.abs(win.doc.zoom - zoomItem.modelData) < 0.001 ? "✓   " : "      ")
                      + Math.round(zoomItem.modelData * 100) + "%"
                onTriggered: pane.setZoom(zoomItem.modelData)
            }
        }
    }

    GlassMenu {
        id: contextMenu
        onClosed: pane.focusView()
        Entry { text: qsTr("Copiar"); enabled: pane.view.hasSelection; onTriggered: pane.view.copySelection() }
        Entry { text: qsTr("Selecionar tudo"); onTriggered: pane.view.selectAll() }
        GlassMenuSeparator {}
        Entry { text: qsTr("Localizar…"); onTriggered: win.openSearch() }
        GlassMenuSeparator {}
        Entry { text: qsTr("Ajustar à largura"); onTriggered: pane.setZoomMode("width") }
        Entry { text: qsTr("Ajustar à página"); onTriggered: pane.setZoomMode("page") }
        Entry { text: qsTr("Girar à direita"); onTriggered: pane.rotate(1) }
        GlassMenuSeparator {}
        Entry { text: qsTr("Imprimir…"); enabled: !App.printing; onTriggered: win.printDocument() }
        GlassMenuSeparator { visible: win.fullScreen }
        Entry { text: qsTr("Sair da tela cheia"); visible: win.fullScreen; onTriggered: win.setFullScreen(false) }
    }

    GlassMenu {
        id: tabMenu
        property Document target: null
        onClosed: pane.focusView()
        Entry { text: qsTr("Fechar aba"); onTriggered: win.closeDocument(tabMenu.target) }
        Entry { text: qsTr("Fechar as outras"); enabled: Documents.count > 1; onTriggered: Documents.closeOthers(tabMenu.target) }
        GlassMenuSeparator {}
        Entry { text: qsTr("Abrir a pasta do arquivo"); onTriggered: App.openFolder(tabMenu.target.filePath) }
    }

    // ---------- Janelinhas ----------
    ConfirmDialog {
        id: linkDialog
        property string url
        onConfirmed: {
            if (!App.openExternalLink(url))
                toast.show(qsTr("Não foi possível abrir o link."))
        }
        onClosed: pane.focusView()
    }

    ConfirmDialog {
        id: clearDialog
        function ask() {
            danger = true
            openWith(qsTr("Limpar o histórico?"),
                     qsTr("A lista de documentos recentes e a última página lida de cada documento serão apagadas deste computador."),
                     qsTr("Limpar"))
        }
        onConfirmed: { Documents.clearHistory(); toast.show(qsTr("Histórico apagado.")) }
        onClosed: pane.focusView()
    }

    AboutDialog {
        id: aboutDialog
        appName: "PPDF"
        version: App.version
        iconSource: "qrc:/ppdf/icons/ppdf.svg"
        description: qsTr("Visualizador de documentos PDF do Perspicio OS")
        details: qsTr("Software livre · Licença MIT\nRenderização: Qt PDF (PDFium)\nSem anúncios, sem rastreamento, funciona sem internet.")
        onClosed: pane.focusView()
    }

    FileDialog {
        id: openDialog
        title: qsTr("Abrir documento")
        fileMode: FileDialog.OpenFiles
        nameFilters: [qsTr("Documentos PDF (*.pdf *.PDF)"), qsTr("Todos os arquivos (*)")]
        onAccepted: {
            const list = []
            for (const u of selectedFiles) list.push(u.toString())
            Documents.openFiles(list)
        }
        onRejected: pane.focusView()
    }

    // ---------- Janela ----------
    RowLayout {
        anchors.fill: parent
        spacing: 0

        NavigationSidebar {
            id: sidebar
            Layout.fillHeight: true
            Layout.preferredWidth: Theme.sidebarWidth
            visible: win.sidebarShown
            cornerRadius: win.innerCornerRadius
            document: win.doc
            onPageRequested: page => { pane.goToPage(page); pane.focusView() }
            onLocationRequested: (page, location) => { pane.goToLocation(page, location); pane.focusView() }
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            TitleBar {
                id: titleBar
                visible: !win.fullScreen
                leftMargin: 14

                ToolbarButton {
                    glyph: "◧"
                    accessibleName: Settings.sidebarVisible ? qsTr("Esconder o painel lateral") : qsTr("Mostrar o painel lateral")
                    visible: Documents.count > 0
                    onClicked: win.toggleSidebar()
                }
                Text {
                    Layout.fillWidth: true
                    Layout.minimumWidth: 40
                    Layout.leftMargin: 4
                    text: win.doc ? win.doc.fileName : "PPDF"
                    color: Theme.text
                    font.pixelSize: Theme.fontTitle
                    font.weight: Font.DemiBold
                    elide: Text.ElideMiddle
                    Accessible.role: Accessible.Heading
                    Accessible.name: text
                }
                PageField {
                    id: pageField
                    visible: win.ready && win.width >= 640
                    document: win.ready ? win.doc : null
                    onPageRequested: page => pane.goToPage(page)
                    onFinished: pane.focusView()
                }
                Item { Layout.preferredWidth: 4; visible: pageField.visible }
                RowLayout {
                    spacing: 2
                    visible: win.width >= 760 && Documents.count > 0
                    enabled: win.ready
                    ToolbarButton { glyph: "−"; accessibleName: qsTr("Reduzir"); onClicked: pane.zoomStep(-1) }
                    ZoomLabel {
                        id: zoomLabel
                        zoom: win.doc ? win.doc.zoom : 1
                        onClicked: zoomMenu.popup(zoomLabel, zoomLabel.width / 2 - Theme.menuWidth / 2, zoomLabel.height + 6)
                    }
                    ToolbarButton { glyph: "+"; accessibleName: qsTr("Ampliar"); onClicked: pane.zoomStep(1) }
                }
                Item { Layout.preferredWidth: 4; visible: win.width >= 760 && Documents.count > 0 }
                ToolbarButton {
                    glyph: "⌕"
                    accessibleName: qsTr("Localizar no documento")
                    visible: Documents.count > 0
                    enabled: win.ready
                    onClicked: pane.searchBar.shown ? pane.searchBar.close() : win.openSearch()
                }
                ToolbarButton {
                    glyph: "⤢"
                    accessibleName: qsTr("Tela cheia")
                    visible: win.width >= 640 && Documents.count > 0
                    onClicked: win.setFullScreen(true)
                }
                ToolbarButton {
                    id: menuButton
                    glyph: "⋯"
                    accessibleName: qsTr("Menu")
                    onClicked: mainMenu.popup(menuButton, menuButton.width - Theme.menuWidth, menuButton.height + 4)
                }
            }

            TabStrip {
                id: tabStrip
                visible: Documents.count > 1 && !win.fullScreen
                Layout.fillWidth: true
                Layout.leftMargin: 10
                Layout.rightMargin: 10
                Layout.bottomMargin: Theme.toolbarSpacing
                tabs: Documents.documents
                currentIndex: Documents.currentIndex
                onActivated: index => Documents.currentIndex = index
                onCloseRequested: index => win.closeDocument(Documents.at(index))
                onMoved: (from, to) => Documents.moveDocument(from, to)
                onMenuRequested: (index, x, y) => {
                    tabMenu.target = Documents.at(index)
                    tabMenu.popup(tabStrip, x, y)
                }
            }

            Item {
                id: stage
                Layout.fillWidth: true
                Layout.fillHeight: true
                // Afastada das bordas arredondadas da janela (o documento não cobre os cantos)
                readonly property int inset: win.maximized || win.fullScreen ? 0 : 6
                Layout.leftMargin: win.sidebarShown ? 0 : inset
                Layout.rightMargin: inset
                Layout.bottomMargin: inset
                clip: true

                DocumentPane {
                    id: pane
                    anchors.fill: parent
                    visible: Documents.count > 0
                    document: win.doc
                    immersive: win.fullScreen
                    focusBlocked: win.modalOpen
                    onContextMenuRequested: (x, y) => {
                        const p = pane.mapToItem(stage, x, y)
                        contextMenu.popup(stage, p.x, p.y)
                    }
                    onExternalLinkRequested: url => win.requestExternalLink(url)
                    onNotify: message => toast.show(message)
                }

                // Sem documento: abrir ou escolher um recente
                Column {
                    anchors.centerIn: parent
                    visible: Documents.count === 0
                    spacing: 4
                    EmptyState {
                        width: 420
                        height: 250
                        iconSource: "qrc:/ppdf/icons/ppdf.svg"
                        title: qsTr("Nenhum documento aberto")
                        message: qsTr("Abra um PDF ou arraste um para cá.")
                        actionText: qsTr("Abrir documento…")
                        onActionTriggered: win.openFiles()
                    }
                    SidebarSection {
                        visible: Documents.recentFiles.length > 0
                        text: qsTr("Recentes")
                        width: 360
                        anchors.horizontalCenter: parent.horizontalCenter
                    }
                    Repeater {
                        model: Documents.recentFiles.slice(0, 5)
                        delegate: SidebarItem {
                            id: recentRow
                            required property var modelData
                            width: 360
                            anchors.horizontalCenter: parent ? parent.horizontalCenter : undefined
                            iconSource: "image://icon/application-pdf"
                            text: recentRow.modelData.name
                            onClicked: win.openRecent(recentRow.modelData.path)
                            Text {
                                height: Theme.sidebarItemHeight
                                verticalAlignment: Text.AlignVCenter
                                text: recentRow.modelData.folder
                                color: Theme.subtext
                                font.pixelSize: Theme.fontCaption
                                elide: Text.ElideMiddle
                                width: Math.min(implicitWidth, 150)
                            }
                        }
                    }
                }

                // Barra flutuante da tela cheia
                GlassPanel {
                    id: fsBar
                    anchors.horizontalCenter: parent.horizontalCenter
                    anchors.bottom: parent.bottom
                    anchors.bottomMargin: 24
                    width: fsRow.implicitWidth + 20
                    height: 50
                    radius: height / 2
                    visible: opacity > 0
                    opacity: win.fullScreen && (!win.idle || barHover.hovered) ? 1 : 0
                    Behavior on opacity { NumberAnimation { duration: Theme.durationNav } }
                    HoverHandler { id: barHover }

                    Row {
                        id: fsRow
                        anchors.centerIn: parent
                        spacing: 2
                        ToolbarButton { glyph: "‹"; accessibleName: qsTr("Página anterior"); enabled: win.ready; onClicked: pane.previousPage() }
                        Text {
                            width: Math.max(implicitWidth + 12, 80)
                            height: Theme.toolbarButtonSize
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                            text: win.ready ? qsTr("%1 de %2").arg(win.doc.currentPage + 1).arg(win.doc.pageCount) : ""
                            color: Theme.subtext
                            font.pixelSize: Theme.fontSmall
                        }
                        ToolbarButton { glyph: "›"; accessibleName: qsTr("Próxima página"); enabled: win.ready; onClicked: pane.nextPage() }
                        Separator { vertical: true; anchors.verticalCenter: parent.verticalCenter }
                        ToolbarButton { glyph: "−"; accessibleName: qsTr("Reduzir"); enabled: win.ready; onClicked: pane.zoomStep(-1) }
                        ZoomLabel {
                            id: fsZoom
                            enabled: win.ready
                            zoom: win.doc ? win.doc.zoom : 1
                            onClicked: zoomMenu.popup(fsZoom, fsZoom.width / 2 - Theme.menuWidth / 2, -zoomMenu.implicitHeight - 6)
                        }
                        ToolbarButton { glyph: "+"; accessibleName: qsTr("Ampliar"); enabled: win.ready; onClicked: pane.zoomStep(1) }
                        Separator { vertical: true; anchors.verticalCenter: parent.verticalCenter }
                        ToolbarButton { glyph: "↺"; accessibleName: qsTr("Girar à esquerda"); enabled: win.ready; onClicked: pane.rotate(-1) }
                        ToolbarButton { glyph: "↻"; accessibleName: qsTr("Girar à direita"); enabled: win.ready; onClicked: pane.rotate(1) }
                        ToolbarButton { glyph: "⤡"; accessibleName: qsTr("Sair da tela cheia"); onClicked: win.setFullScreen(false) }
                    }
                }

                // Mexer o mouse na tela cheia mostra a barra de novo
                HoverHandler {
                    enabled: win.fullScreen
                    onPointChanged: win.poke()
                }
            }
        }
    }

    ProgressCard {
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 40
        shown: App.printing
        text: qsTr("Imprimindo… página %1 de %2").arg(Math.min(App.printDone + 1, App.printTotal)).arg(App.printTotal)
        value: App.printTotal > 0 ? App.printDone / App.printTotal : 0
        cancelable: true
        onCanceled: App.cancelPrint()
    }

    // Arrastar PDFs do Fine (ou de qualquer lugar) para a janela abre cada um numa aba
    DropArea {
        anchors.fill: parent
        keys: ["text/uri-list"]
        onDropped: drop => {
            if (!drop.hasUrls) return
            const list = []
            for (const u of drop.urls) {
                const s = u.toString()
                if (s.startsWith("file:")) list.push(s)
            }
            if (list.length > 0) {
                Documents.openFiles(list)
                drop.accept(Qt.CopyAction)
            }
        }
    }

    Toast {
        id: toast
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 46
    }
}
