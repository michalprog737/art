import QtQuick
Canvas { // ikony kreskowe 24×24 ze ścieżek SVG, bez dodatkowych bibliotek
    id: c
    property string name
    property color color: Theme.dim
    readonly property var paths: ({
        help: "M9 9.5a3 3 0 1 1 4.5 2.6c-1 .6-1.5 1.200-1.500 2.400M12 17.500v.2M12 3a9 9 0 1 0 0 18a9 9 0 0 0 0-18", ok: "M5 12.5l4.5 4.5L19 7.5", undo: "M9 6L4 11l5 5M4 11h10a5 5 0 0 1 5 5v2", redo: "M15 6l5 5l-5 5M20 11H10a5 5 0 0 0-5 5v2", sync: "M4 9h14M14 5l4 4l-4 4M20 16H6M10 12l-4 4l4 4",
        eye: "M2 12c4-7 16-7 20 0c-4 7-16 7-20 0M12 9.5a2.5 2.5 0 1 0 0 5a2.5 2.5 0 0 0 0-5", no: "M3 11c4 6 14 6 18 0", plus: "M12 5v14M5 12h14",
        del: "M5 7h14M10 7V4h4v3M7 7l1 13h8l1-13", dup: "M8 8h12v12H8zM16 8V4H4v12h4", up: "M6 14l6-6l6 6", down: "M6 10l6 6l6-6",
        t0: "M4 20C12 20 12 4 20 4M4 4v16h16", t1: "M4 20h16M6 16l3-6l3 3l3-8l3 11", t2: "M12 4a8 8 0 1 0 0 16zM12 4a8 8 0 0 1 0 16", t3: "M9 5a5 5 0 1 0 0 10a5 5 0 0 0 0-10M15 9a5 5 0 1 0 0 10a5 5 0 0 0 0-10", t4: "M5 5h14v14H5z", t5: "M4 5h16v14H4zM4 16l5-5l4 4l3-3l4 4M15.500 8.500v.2", flipH: "M12 4v16M9 7L4 17h5zM15 7l5 10h-5z", flipV: "M4 12h16M7 9L17 4v5zM7 15l10 5v-5z", clip: "M8 4v9h9M13 9l4 4l-4 4", paste: "M6 6h12v14H6zM9 4h6v4H9z", brush: "M19 4L10 14M10 14c-3-1-4 2-6 5c4 1 8 0 7-4" })
    width: 20; height: 20; onColorChanged: requestPaint(); onNameChanged: requestPaint()
    onPaint: { const x = getContext("2d"); x.reset(); x.scale(width / 24, height / 24); x.strokeStyle = color; x.lineWidth = 1.6; x.lineCap = "round"; x.lineJoin = "round"; x.path = paths[name] || ""; x.stroke() }
}
