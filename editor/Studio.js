.pragma library

var ink = "#181d27"
var text = "#414651"
var muted = "#606977"
var subtle = "#747b89"
var border = "#d5d7da"
var rule = "#e9eaeb"
var canvas = "#f8f9fb"
var hover = "#f4f5f7"
var accent = "#7f56d9"
var deep = "#6941c6"
var pressed = "#53389e"
var tint = "#f4f0ff"
var highlight = "#e4d7ff"
var success = "#00875a"
var danger = "#c33228"

function fileColor(ext) {
    if (ext === "PDF") return danger
    return ["ODS", "XLSX"].includes(ext) ? success : deep
}

// Qt maps Control to Command on macOS. Leave the actual key sequences
// intact and format only the labels displayed to the user.
function shortcut(text) {
    if (Qt.platform.os !== "osx") return text
    return text.replace(/Ctrl[+ ]Shift[+ ]/g, "⇧⌘")
               .replace(/Ctrl[+ ]H\b/g, "⌥⌘F")
               .replace(/Ctrl[+ ]/g, "⌘")
               .replace(/Alt[+ ]/g, "⌥")
}
