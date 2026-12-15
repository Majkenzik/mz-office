import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import MzOffice

ApplicationWindow {
    id: win
    visible: true
    width: 1160
    height: 850
    minimumWidth: 720
    minimumHeight: 480
    readonly property bool mac: Qt.platform.os === "osx"
    flags: mac ? Qt.Window | Qt.ExpandedClientAreaHint | Qt.NoTitleBarBackgroundHint
               : Qt.Window | Qt.FramelessWindowHint
    color: "transparent"
    background: Rectangle { radius: frame.corner; color: "#eff2f0" }
    title: page.ready ? (page.modified ? "• " : "") + page.title + " — MZ Office" : "MZ Office"
    font.family: mac ? Qt.application.font.family : "Adwaita Sans"
    font.pixelSize: 14
    palette.highlight: "#147a56"
    palette.highlightedText: "white"
    palette.text: "#19352b"
    palette.windowText: "#19352b"
    property bool allowClose: false
    property string message
    property string lastSave
    property bool protectedDraft: false
    property bool fitWidth: width < 850
    property real manualZoom: 1
    property var picker: null
    property bool picking: false
    property bool pickingImage: false
    property string initialFile: ""
    Connections {
        target: win.picker
        ignoreUnknownSignals: true
        function onFinderFile() { win.requestOpen(":import") }
        function onFinished(result) {
            win.picking = false
            if (result === "Y" && win.pickingImage) page.insertPicture()
            else if (result === "Y") win.requestOpen(":import")
            else if (result === "E") win.notifyError("Nie można wczytać pliku. Sprawdź jego typ i uprawnienia.")
        }
    }
    onFreeChanged: if (mac && free && picker) Qt.callLater(() => win.picker.receivePending())
    function menuFind(replace) {
        if (cellBar.complete(0)) findBar.show(replace)
    }
    function choose(pdfOnly, image = false) {
        if (picking || !picker) return
        picking = true
        pickingImage = image
        picker.choose(pdfOnly, image)
    }
    property string location: "documents/"
    readonly property bool free: !picking && !panel.visible && !slash.visible && !pdfTools.dialogOpen && !sheetName.visible

    function setZoom(value) {
        manualZoom = Math.min(2, Math.max(0.5, Math.round(value * 100) / 100))
        fitWidth = false
    }
    function notifyError(text) {
        if (panel.visible) panel.error = text
        else if (!pdfTools.feedback(text)) {
            message = text
            messageTimer.restart()
        }
    }
    function requestOpen(name) {
        if (!cellBar.complete(0)) return
        if (page.modified) {
            panel.pending = name
            panel.show("discard")
        } else finishOpen(name)
    }
    function finishOpen(name) {
        if (name === ":close") {
            page.discardDraft()
            allowClose = true
            win.close()
        } else if (page.open(name)) panel.close()
    }
    function saveDialog(pdfExport, next) {
        if (!page.ready || !cellBar.complete(0)) return
        if (mac) {
            if (page.pdf || !picker || picking) return
            picking = true
            const saved = picker.saveAs(page, pdfExport)
            picking = false
            if (saved) {
                panel.close()
                if (next) finishOpen(next)
            }
            return
        }
        panel.afterSave = next || ""
        format.model = pdfExport || page.pdf ? ["PDF"] : page.sheet ? ["ODS", "XLSX"] : ["ODT", "DOCX"]
        format.currentIndex = Math.max(0, format.model.indexOf(page.format.toUpperCase()))
        const ext = format.currentText.toLowerCase()
        const files = page.files()
        const base = page.title + (files.includes(page.title + "." + ext) ? " — kopia" : "")
        let proposed = base
        for (let i = 2; files.indexOf(proposed + "." + ext) !== -1; ++i)
            proposed = base + " " + i
        fileName.text = proposed
        panel.show("save")
        fileName.forceActiveFocus()
        fileName.selectAll()
    }
    function save() {
        if (page.saveCopy(fileName.text, format.currentText.toLowerCase())) {
            panel.close()
            if (panel.afterSave) finishOpen(panel.afterSave)
        }
    }
    function saveActive() {
        if (!cellBar.complete(0)) return
        if (page.canSave && !page.pdf) {
            if (page.modified) page.save()
        } else saveDialog(false)
    }
    onClosing: function(event) {
        if (win.picking) { event.accepted = false; return }
        if (!cellBar.complete(0)) {
            event.accepted = false
            return
        }
        if (page.modified && !allowClose) {
            event.accepted = false
            panel.pending = ":close"
            panel.show("discard")
        }
    }
    Component.onCompleted: {
        if (initialFile) page.open(initialFile)
    }
    // MenuBar is native on macOS. Leave KDE's shortcuts and custom frame intact.
    menuBar: MenuBar {
        visible: win.mac
        Menu {
            title: "Plik"
            Action { text: "Nowy dokument"; shortcut: win.mac ? "Ctrl+N" : ""; enabled: win.free; onTriggered: win.requestOpen(":blank") }
            Action { text: "Nowy arkusz"; shortcut: win.mac ? "Ctrl+Shift+N" : ""; enabled: win.free; onTriggered: win.requestOpen(":sheet") }
            Action { text: "Otwórz…"; shortcut: win.mac ? "Ctrl+O" : ""; enabled: win.free; onTriggered: win.choose(false) }
            Action { text: "Pliki lokalne…"; enabled: win.free; onTriggered: panel.show("open") }
            MenuSeparator {}
            Action { text: "Zapisz"; shortcut: win.mac ? "Ctrl+S" : ""; enabled: win.free && page.ready && !page.pdf; onTriggered: win.saveActive() }
            Action { text: "Zapisz jako…"; shortcut: win.mac ? "Ctrl+Shift+S" : ""; enabled: win.free && page.ready && !page.pdf; onTriggered: win.saveDialog(false) }
            Action { text: "Eksportuj PDF…"; shortcut: win.mac ? "Ctrl+Shift+E" : ""; enabled: win.free && page.ready && !page.pdf; onTriggered: win.saveDialog(true) }
            MenuSeparator {}
            Action { text: "Zamknij dokument"; shortcut: win.mac ? "Ctrl+W" : ""; enabled: win.free && page.ready; onTriggered: win.requestOpen(":home") }
        }
        Menu {
            title: "Edycja"
            Action { text: "Cofnij"; shortcut: win.mac ? "Ctrl+Z" : ""; enabled: win.free && page.activeFocus && !!page.tools.Undo; onTriggered: page.command("Undo") }
            Action { text: "Ponów"; shortcut: win.mac ? "Ctrl+Shift+Z" : ""; enabled: win.free && page.activeFocus && !!page.tools.Redo; onTriggered: page.command("Redo") }
            MenuSeparator {}
            Action { text: "Znajdź…"; shortcut: win.mac ? "Ctrl+F" : ""; enabled: win.free && page.ready; onTriggered: win.menuFind(false) }
            Action { text: "Znajdź i zamień…"; shortcut: win.mac ? "Ctrl+Alt+F" : ""; enabled: win.free && page.ready && !page.pdf && !page.sheet; onTriggered: win.menuFind(true) }
        }
    }

    Shortcut { sequences: [StandardKey.New]; enabled: !win.mac && win.free; onActivated: win.requestOpen(":blank") }
    Shortcut { sequence: "Ctrl+Shift+N"; enabled: !win.mac && win.free; onActivated: win.requestOpen(":sheet") }
    Shortcut { sequences: [StandardKey.Open]; enabled: !win.mac && win.free; onActivated: panel.show("open") }
    Shortcut { sequences: [StandardKey.Save]; enabled: !win.mac && win.free && page.ready; onActivated: win.saveActive() }
    Shortcut { sequence: "Ctrl+Shift+S"; enabled: !win.mac && win.free && page.ready; onActivated: win.saveDialog(false) }
    Shortcut { sequence: "Ctrl+Shift+E"; enabled: !win.mac && win.free && page.ready && !page.pdf; onActivated: win.saveDialog(true) }
    Shortcut { sequence: "Ctrl+W"; enabled: !win.mac && win.free && page.ready; onActivated: win.requestOpen(":home") }
    Shortcut { sequences: [StandardKey.Find]; enabled: !win.mac && win.free && page.ready; onActivated: findBar.show() }
    Shortcut {
        sequence: "Ctrl+G"; enabled: win.free && page.ready
        onActivated: {
            if (page.sheet) cellBar.selectAddress()
            else pageField.selectNumber()
        }
    }
    Shortcut { sequence: "Ctrl+H"; enabled: !win.mac && win.free && page.ready && !page.sheet && !page.pdf; onActivated: findBar.show(true) }
    Shortcut { sequence: "Ctrl+/"; enabled: win.free && page.ready && !page.sheet && !page.pdf; onActivated: slash.show(false, false) }
    Shortcut { sequence: "Ctrl+0"; enabled: win.free; onActivated: win.setZoom(1) }
    Shortcut { sequence: "Ctrl++"; enabled: win.free; onActivated: win.setZoom(page.zoom + 0.1) }
    Shortcut { sequence: "Ctrl+-"; enabled: win.free; onActivated: win.setZoom(page.zoom - 0.1) }

    component Rule: Rectangle {
        height: 1; width: parent.width; color: "#dfe4e1"
    }
    header: WindowFrame {
        id: frame
        host: win
        RowLayout {
            enabled: !win.picking
            clip: true
            anchors.fill: parent; anchors.leftMargin: win.mac ? 86 : 18; anchors.rightMargin: frame.controlsWidth + 16
            spacing: win.width >= 880 ? 9 : 6
            AbstractButton {
                objectName: "home"
                implicitWidth: 34; implicitHeight: 34
                Accessible.name: "Ekran startowy"
                ToolTip.visible: hovered && page.ready
                ToolTip.text: "Ekran startowy  ·  Ctrl+W"
                contentItem: Image { source: "qrc:/assets/icon.svg"; sourceSize.width: 96; sourceSize.height: 96 }
                onClicked: if (page.ready) win.requestOpen(":home")
            }
            Label { visible: !page.ready || win.width >= 1040; text: "MZ Office"; font.pixelSize: 16; font.weight: Font.DemiBold; color: "#1d3329" }
            Label { visible: page.ready && win.width >= 1040; text: "/"; color: "#a9b5ad"; font.pixelSize: 17; leftPadding: 5; rightPadding: 5 }
            Label {
                visible: page.ready
                objectName: "documentTitle"
                text: page.title; textFormat: Text.PlainText
                elide: Text.ElideMiddle; color: "#264538"; font.weight: Font.Medium
                Layout.fillWidth: true
                Layout.minimumWidth: Math.min(implicitWidth, 56)
                Layout.maximumWidth: Math.min(Math.ceil(implicitWidth) + 1, win.width * 0.24)
            }
            Rectangle {
                visible: page.ready && win.width > 840
                color: page.pdf ? "#faeae4" : page.sheet ? "#e4f2e7" : "#eaf0fb"; radius: 5; width: 46; height: 21
                Label {
                    anchors.centerIn: parent; text: page.format.toUpperCase(); font.weight: Font.DemiBold
                    font.pixelSize: 11; color: page.pdf ? "#a5482e" : page.sheet ? "#146748" : "#34599c"
                }
            }
            Rectangle { visible: page.modified; width: 7; height: 7; radius: 4; color: "#168057" }
            Item { objectName: "titleSpace"; Layout.fillWidth: true; Layout.minimumWidth: 52; Layout.fillHeight: true }
            Label {
                visible: !page.ready
                text: "Praca offline"; font.pixelSize: 13; color: "#31654f"
                leftPadding: 15
                Rectangle { width: 7; height: 7; radius: 4; color: "#168057"; anchors.verticalCenter: parent.verticalCenter }
            }
            ActionButton {
                visible: page.ready && win.width >= 600
                text: win.width >= 900 ? "Nowy" : ""
                objectName: "new"
                glyph: "M10 4V16 M4 10H16"
                hint: page.sheet ? "Nowy arkusz  ·  Ctrl+Shift+N" : "Nowy dokument  ·  Ctrl+N"
                onClicked: win.requestOpen(page.sheet ? ":sheet" : ":blank")
            }
            ActionButton {
                visible: page.ready && win.width >= 600
                text: win.width >= 900 ? "Otwórz" : ""
                objectName: "open"
                glyph: "M2 15V5Q2 3.5 3.5 3.5H7L9 6H15Q16.5 6 16.5 7.5V9 M2 15L4.5 9H18L15.5 16H3Q2 16 2 15"
                hint: "Otwórz dokument  ·  Ctrl+O"
                onClicked: if (win.mac && win.picker) win.choose(false); else panel.show("open")
            }
            ActionButton {
                visible: page.ready && !page.pdf && win.width >= 600
                objectName: "exportPdf"
                text: win.width >= 820 ? "PDF" : ""
                glyph: "M10 3V13M6 9L10 13L14 9 M3 13V17H17V13"
                hint: "Eksportuj PDF  ·  Ctrl+Shift+E"
                onClicked: win.saveDialog(true)
            }
            ActionButton {
                visible: page.canSave && !page.pdf && win.width >= 600
                objectName: "saveCopy"
                hint: "Zapisz jako  ·  Ctrl+Shift+S"
                glyph: "M8 3H17V13H14 M3 7H12V17H3Z"
                onClicked: win.saveDialog(false)
            }
            ActionButton {
                visible: page.ready && !(win.mac && page.pdf)
                text: win.width < 600 ? "" : page.pdf ? "Zapisz kopię" : "Zapisz"
                objectName: "save"
                primary: true
                enabled: !page.pdf || page.canAnnotate
                glyph: "M4 3H13L17 7V16Q17 17 16 17H4Q3 17 3 16V4Q3 3 4 3 M6.5 3V8H12.5V3 M6.5 17V12H13.5V17"
                hint: (page.pdf ? "Zapisz kopię" : "Zapisz") + "  ·  Ctrl+S"
                onClicked: win.saveActive()
            }
        }
    }
    Home {
        id: home
        bottomLeftRadius: frame.corner
        bottomRightRadius: frame.corner
        visible: !page.ready
        anchors.fill: parent
        editor: page
        location: win.location
        onOpenFile: name => win.requestOpen(name)
        onBrowse: if (win.mac && win.picker) win.choose(false); else panel.show("open")
        onBrowsePdf: if (win.picker) win.choose(true); else panel.show("open", true)
    }
    SlashMenu { id: slash; editor: page; hasPicker: !!win.picker; onPicture: win.choose(false, true) }
    SheetName { id: sheetName; editor: page }

    Rectangle {
        id: bar
        visible: page.ready
        width: parent.width; height: 48; color: "#fafbfa"
        Rule { anchors.bottom: parent.bottom }
        FindBar {
            id: findBar; objectName: "findBar"
            anchors.centerIn: parent
            writer: page
            onResultMessage: value => {
                feedback.text = value + "  ·  Ctrl+Z, aby cofnąć"
                feedbackTime.restart()
            }
        }
        FormatBar {
            anchors.centerIn: parent
            visible: !page.pdf && !findBar.visible
            editor: page; available: win.width
            onShowMenu: table => slash.show(false, table)
            onRequestSum: {
                if (cellBar.complete(0)) page.autoSum()
            }
            onFind: findBar.show()
            onRenameSheet: sheetName.show()
        }
        PdfTools {
            id: pdfTools
            editor: page; anchors.centerIn: parent
            visible: page.pdf && !findBar.visible
            onFind: findBar.show()
        }
    }
    CellBar {
        id: cellBar
        editor: page; visible: page.sheet
        y: bar.height; width: parent.width; height: visible ? 40 : 0
    }
    SheetHeaders {
        id: headers
        y: cellBar.y + cellBar.height; width: parent.width; height: parent.height - y
        visible: page.sheet
        editor: page; viewport: view
    }

    Flickable {
        id: view
        objectName: "documentView"
        visible: page.ready
        x: page.sheet ? headers.gutter : 0
        y: headers.y + (page.sheet ? headers.headerHeight : 0)
        width: parent.width - x; height: parent.height - y
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        acceptedButtons: Qt.NoButton
        contentWidth: Math.max(width, page.width + (page.sheet ? 0 : 48))
        contentHeight: Math.max(height, page.height + (page.sheet ? 0 : 48))
        ScrollBar.vertical: ScrollBar {}
        ScrollBar.horizontal: ScrollBar {}
        OfficePage {
            id: page
            objectName: "writer"
            zoom: !page.sheet && win.fitWidth && paperWidth > 0 ? (view.width - 48) / paperWidth : win.manualZoom
            viewport: Qt.rect(view.contentX - x, view.contentY - y, view.width, view.height)
            x: Math.round((view.contentWidth - width) / 2)
            y: sheet ? 0 : 24
            focus: true
            Repeater {
                model: page.visibleHighlights
                Rectangle {
                    required property rect modelData
                    x: modelData.x
                    y: modelData.y
                    width: modelData.width
                    height: modelData.height
                    color: "#41169e6d"
                }
            }
            Rectangle {
                visible: page.caretVisible && !page.pdf
                x: page.caret.x
                y: page.caret.y
                width: page.caret.width
                height: page.caret.height
                color: page.sheet ? "#09117954" : "#11734f"
                border.width: page.sheet ? 2 : 0
                border.color: "#078051"
            }
            MouseArea {
                id: pdfSurface
                objectName: "pdfSurface"
                anchors.fill: parent
                visible: page.pdf
                property point start
                property point end
                cursorShape: pdfTools.mode === "copy" ? Qt.IBeamCursor : Qt.CrossCursor
                onPressed: mouse => {
                    start = Qt.point(mouse.x, mouse.y)
                    mouse.accepted = page.onPaper(start)
                    if (!mouse.accepted) return
                    end = start
                    page.forceActiveFocus()
                }
                onPositionChanged: mouse => end = Qt.point(mouse.x, mouse.y)
                onReleased: mouse => {
                    end = Qt.point(mouse.x, mouse.y)
                    const box = Qt.rect(dragRect.x, dragRect.y, dragRect.width, dragRect.height)
                    if (pdfTools.mode === "note") {
                        pdfTools.notePoint = start
                        pdfTools.openDialog("note")
                    } else if (box.width > 2 && box.height > 2) {
                        if (pdfTools.mode === "copy") page.copyPdf(box)
                        else page.annotate(box, "", true)
                    }
                }
                Rectangle {
                    id: dragRect
                    visible: pdfSurface.pressed && pdfTools.mode !== "note"
                    x: Math.min(pdfSurface.start.x, pdfSurface.end.x); y: Math.min(pdfSurface.start.y, pdfSurface.end.y)
                    width: Math.abs(pdfSurface.start.x - pdfSurface.end.x); height: Math.abs(pdfSurface.start.y - pdfSurface.end.y)
                    color: pdfTools.mode === "copy" ? "#55347ec0" : "#99ffdd44"
                }
            }
            onProblem: text => win.notifyError(text)
            onFileChanged: {
                win.message = ""
                messageTimer.stop()
                feedbackTime.stop()
            }
            onSaved: name => { win.lastSave = "Zapisano  ·  " + name; win.protectedDraft = false }
            onCheckpointSaved: win.protectedDraft = true
            onModifiedChanged: win.protectedDraft = false
            onCopied: win.lastSave = "Skopiowano tekst"
            onSlashRequested: slash.show(true, false)
            onOpened: {
                win.fitWidth = !page.sheet && win.width < 850
                win.manualZoom = page.sheet ? 1.15 : 1
                view.contentX = 0
                view.contentY = 0
                win.lastSave = ""
                win.protectedDraft = false
            }
            onScrollTo: (left, top) => {
                view.cancelFlick()
                view.contentX = Math.max(0, Math.min(view.contentWidth - view.width, x + left))
                view.contentY = Math.max(0, Math.min(view.contentHeight - view.height, y + top))
            }
            onRevealCaret: {
                if (caret.height <= 0 || (!activeFocus && !findBar.visible)) return
                const left = x + caret.x
                const top = y + caret.y
                if (top < view.contentY)
                    view.contentY = Math.max(0, top - 24)
                if (top + caret.height > view.contentY + view.height)
                    view.contentY = Math.min(view.contentHeight - view.height, top + caret.height - view.height + 24)
                if (left < view.contentX)
                    view.contentX = Math.max(0, left - 24)
                const right = left + Math.min(caret.width, view.width - 48)
                if (right > view.contentX + view.width)
                    view.contentX = Math.min(view.contentWidth - view.width, right - view.width + 24)
            }
        }
    }

    footer: Rectangle {
        visible: page.ready
        height: 42
        bottomLeftRadius: frame.corner
        bottomRightRadius: frame.corner
        color: "#ffffff"
        Rule {}
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 18
            anchors.rightMargin: 12
            spacing: 6
            ListView {
                id: tabs
                visible: page.sheet
                Layout.preferredWidth: Math.min(win.width * 0.39, contentWidth)
                Layout.preferredHeight: 34
                orientation: ListView.Horizontal; clip: true
                model: page.sheets
                currentIndex: page.currentSheet
                onCurrentIndexChanged: if (currentIndex >= 0) positionViewAtIndex(currentIndex, ListView.Contain)
                delegate: ActionButton {
                    required property int index
                    required property string modelData
                    text: modelData
                    objectName: "sheetTab" + index
                    selected: index === page.currentSheet
                    hint: modelData + "  ·  Kliknij dwukrotnie, aby zmienić nazwę"
                    Accessible.name: modelData
                    onClicked: page.setSheet(index)
                    onDoubleClicked: {
                        page.setSheet(index)
                        sheetName.show()
                    }
                }
            }
            ActionButton {
                objectName: "addSheet"
                visible: page.sheet
                glyph: "M10 4V16 M4 10H16"; hint: "Dodaj kartę"
                onClicked: page.addSheet()
            }
            ActionButton { visible: page.pageCount > 1; enabled: page.pageNumber > 1; glyph: "M12 5L7 10L12 15"; objectName: "previousPage"; hint: "Poprzednia strona  ·  Ctrl+PageUp"; onClicked: page.turnPage(-1) }
            Label { visible: !page.sheet; text: "Strona"; font.pixelSize: 13; color: "#65716c" }
            TextField {
                id: pageField
                objectName: "pageNumber"
                visible: !page.sheet
                Layout.preferredHeight: 28
                Layout.preferredWidth: Math.max(34, 16 + String(page.pageCount).length * 9)
                Accessible.name: "Przejdź do strony"
                ToolTip.visible: hovered && !activeFocus
                ToolTip.text: "Przejdź do strony  ·  Ctrl+G"
                text: String(page.pageNumber)
                color: "#135f47"; font.weight: Font.DemiBold
                horizontalAlignment: Text.AlignHCenter
                selectByMouse: true
                validator: IntValidator { bottom: 1; top: Math.max(1, page.pageCount) }
                background: Rectangle {
                    radius: 5; color: pageField.hovered || pageField.activeFocus ? "#e4f2e9" : "#f2f6f3"
                    border.color: pageField.activeFocus ? (pageField.acceptableInput ? "#138360" : "#b9584b") : "transparent"
                }
                function selectNumber() {
                    forceActiveFocus()
                    selectAll()
                }
                onActiveFocusChanged: {
                    if (activeFocus) selectAll()
                    else text = Qt.binding(() => String(page.pageNumber))
                }
                onAccepted: page.goToPage(Number(text))
                Keys.onEscapePressed: page.forceActiveFocus()
            }
            Label { visible: !page.sheet; text: "z " + page.pageCount; font.pixelSize: 13; color: "#65716c" }
            ActionButton { visible: page.pageCount > 1; enabled: page.pageNumber < page.pageCount; glyph: "M8 5L13 10L8 15"; objectName: "nextPage"; hint: "Następna strona  ·  Ctrl+PageDown"; onClicked: page.turnPage(1) }
            Label {
                visible: !page.sheet && !page.pdf && win.width >= 960 && !!page.tools.WordCount
                leftPadding: 10
                text: (page.tools.CountSelection ? "Zaznaczenie   ·   " : "")
                      + "Słowa  " + (page.tools.WordCount || "0")
                      + (win.width >= 1120 ? "   ·   Znaki  " + (page.tools.CharCount || "0") : "")
                font.pixelSize: 13
                color: "#547063"
            }
            Label {
                objectName: "editorStatus"
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                textFormat: Text.PlainText
                text: page.sheet && page.address.includes(":") && page.tools.RangeSummary ? page.tools.RangeSummary
                      : page.modified ? (win.protectedDraft ? "Kopia awaryjna  ·  niezapisane zmiany" : "Niezapisane zmiany")
                      : win.lastSave ? win.lastSave
                      : page.pdf ? (pdfTools.mode === "note" ? "Kliknij, aby dodać komentarz" : "Przeciągnij po stronie")
                      : page.sheet ? "F2  ·  edytuj komórkę" : "Wpisz /, aby wstawić element"
                elide: Text.ElideMiddle
                font.pixelSize: 13
                color: page.modified ? "#95622b" : "#547063"
            }
            ActionButton {
                visible: !page.sheet
                objectName: "fitWidth"
                glyph: "M2.5 4V16 M17.5 4V16 M5 10H15 M8 7L5 10L8 13 M12 7L15 10L12 13"
                hint: "Dopasuj do szerokości okna"
                selected: win.fitWidth
                onClicked: win.fitWidth = !win.fitWidth
            }
            ActionButton { glyph: "M5 10H15"; hint: "Pomniejsz"; enabled: page.zoom > 0.501; onClicked: win.setZoom(page.zoom - 0.1) }
            ActionButton { text: Math.round(100 * page.zoom) + "%"; hint: "Skala domyślna  ·  Ctrl+0"; onClicked: win.setZoom(1) }
            ActionButton { glyph: "M4 10H16 M10 4V16"; hint: "Powiększ"; enabled: page.zoom < 1.999; onClicked: win.setZoom(page.zoom + 0.1) }
        }
    }

    Label {
        id: feedback
        visible: feedbackTime.running && !win.message
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 12
        anchors.horizontalCenter: parent.horizontalCenter
        padding: 10
        color: "white"
        background: Rectangle { radius: 8; color: "#145b43" }
        Timer { id: feedbackTime; interval: 3000 }
    }
    Rectangle {
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 12
        anchors.horizontalCenter: parent.horizontalCenter
        visible: !!win.message
        color: "#842e29"
        radius: 9
        width: Math.min(win.width - 80, errorLabel.implicitWidth + 32)
        height: errorLabel.implicitHeight + 22
        Label { id: errorLabel; anchors.centerIn: parent; width: parent.width - 32; wrapMode: Text.Wrap; text: win.message; textFormat: Text.PlainText; color: "white" }
        Timer { id: messageTimer; interval: 6000; onTriggered: win.message = "" }
    }

    Popup {
        id: panel
        objectName: "filePanel"
        property string mode
        property string afterSave
        property bool onlyPdf: false
        property string pending
        property string error
        width: 498
        anchors.centerIn: Overlay.overlay
        padding: 24
        modal: true
        focus: true
        closePolicy: Popup.CloseOnEscape
        background: Rectangle { radius: 13; color: "white"; border.color: "#dce3df" }
        Overlay.modal: Rectangle { radius: frame.corner; color: "#50203229" }
        function show(nextMode, pdfOnly) {
            error = ""
            onlyPdf = !!pdfOnly
            if (nextMode === "open") list.model = page.files().filter(n => !onlyPdf || n.toLowerCase().endsWith(".pdf"))
            mode = nextMode
            open()
        }
        onClosed: if (page.ready) page.forceActiveFocus()
        contentItem: ColumnLayout {
            spacing: 16
            Label {
                text: panel.mode === "open" ? (panel.onlyPdf ? "Otwórz PDF" : "Otwórz plik") : panel.mode === "save" ? "Zapisz jako" : "Zapisać zmiany?"
                font.pixelSize: 21
                font.weight: Font.DemiBold
                color: "#1b2b24"
            }
            Label {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                color: "#5b6961"
                textFormat: Text.PlainText
                text: panel.mode === "discard" ? "Dokument „" + page.title + "” zawiera niezapisane zmiany."
                     : panel.mode === "open" && !list.count ? (win.picker ? "Wskaż plik, aby otworzyć jego lokalną kopię. Oryginał pozostanie bez zmian." : "Dodaj pliki do katalogu " + win.location)
                     : win.location
            }
            RowLayout {
                visible: panel.mode === "save"
                Layout.fillWidth: true
                TextField {
                    id: fileName
                    objectName: "fileName"
                    Layout.fillWidth: true
                    selectByMouse: true
                    placeholderText: "Nazwa dokumentu"
                    Accessible.name: placeholderText
                    onTextEdited: panel.error = ""
                    onAccepted: win.save()
                }
                ComboBox {
                    id: format
                    objectName: "format"
                    model: []
                    Accessible.name: "Format pliku"
                    Layout.preferredWidth: 100
                }
            }
            ListView {
                id: list
                objectName: "files"
                visible: panel.mode === "open" && count > 0
                Layout.fillWidth: true
                Layout.preferredHeight: Math.min(count * 42, 252)
                clip: true
                ScrollBar.vertical: ScrollBar {}
                delegate: ItemDelegate {
                    required property string modelData
                    text: modelData
                    contentItem: Label { text: modelData; textFormat: Text.PlainText; elide: Text.ElideMiddle }
                    width: ListView.view.width
                    height: 42
                    onClicked: win.requestOpen(modelData)
                }
            }
            Label { text: panel.error; visible: !!text; Layout.fillWidth: true; color: "#a12f25"; wrapMode: Text.Wrap }
            RowLayout {
                Layout.fillWidth: true
                ActionButton {
                    visible: panel.mode === "open" && !!win.picker
                    objectName: "browse"
                    text: "Wskaż plik…"
                    primary: true
                    enabled: !win.picking
                    onClicked: win.choose(panel.onlyPdf)
                }
                ActionButton {
                    visible: panel.mode === "discard"
                    objectName: "discardChanges"
                    text: "Porzuć"
                    ink: "#ab3932"
                    onClicked: win.finishOpen(panel.pending)
                }
                Item { Layout.fillWidth: true }
                ActionButton { text: "Anuluj"; onClicked: panel.close() }
                ActionButton {
                    visible: panel.mode === "discard" && page.canSave && !page.pdf
                    text: "Zapisz jako…"
                    onClicked: win.saveDialog(false, panel.pending)
                }
                ActionButton {
                    objectName: "confirm"
                    primary: true
                    visible: panel.mode !== "open"
                    text: panel.mode === "discard" && (!page.canSave || page.pdf) ? "Zapisz jako…" : "Zapisz"
                    onClicked: {
                        if (panel.mode === "save") win.save()
                        else if (!page.canSave || page.pdf) win.saveDialog(false, panel.pending)
                        else if (page.save()) win.finishOpen(panel.pending)
                    }
                }
            }
        }
    }
}
