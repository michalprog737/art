import QtQuick
Canvas { // ikony kreskowe 24×24 ze ścieżek SVG, bez dodatkowych bibliotek
    id: c
    property string name
    property color color: Theme.dim
    readonly property var paths: ({
        help: "M9 9.5a3 3 0 1 1 4.5 2.6c-1 .6-1.5 1.200-1.500 2.400M12 17.500v.2M12 3a9 9 0 1 0 0 18a9 9 0 0 0 0-18", ok: "M5 12.5l4.5 4.5L19 7.5", undo: "M9 6L4 11l5 5M4 11h10a5 5 0 0 1 5 5v2", redo: "M15 6l5 5l-5 5M20 11H10a5 5 0 0 0-5 5v2", sync: "M4 9h14M14 5l4 4l-4 4M20 16H6M10 12l-4 4l4 4",
        eye: "M2 12c4-7 16-7 20 0c-4 7-16 7-20 0M12 9.5a2.5 2.5 0 1 0 0 5a2.5 2.5 0 0 0 0-5", no: "M3 11c4 6 14 6 18 0", plus: "M12 5v14M5 12h14",
        del: "M5 7h14M10 7V4h4v3M7 7l1 13h8l1-13", dup: "M8 8h12v12H8zM16 8V4H4v12h4", up: "M6 14l6-6l6 6", down: "M6 10l6 6l6-6",
        t0: "M4 20C12 20 12 4 20 4M4 4v16h16", t1: "M4 20h16M6 16l3-6l3 3l3-8l3 11", t2: "M12 4a8 8 0 1 0 0 16zM12 4a8 8 0 0 1 0 16", t3: "M9 5a5 5 0 1 0 0 10a5 5 0 0 0 0-10M15 9a5 5 0 1 0 0 10a5 5 0 0 0 0-10", t4: "M5 5h14v14H5z", t5: "M4 5h16v14H4zM4 16l5-5l4 4l3-3l4 4M15.500 8.500v.2", flipH: "M12 4v16M9 7L4 17h5zM15 7l5 10h-5z", flipV: "M4 12h16M7 9L17 4v5zM7 15l10 5v-5z", clip: "M8 4v9h9M13 9l4 4l-4 4", paste: "M6 6h12v14H6zM9 4h6v4H9z", hand: "M7 12V6.500a1.500 1.500 0 0 1 3 0V11M10 11V4.500a1.500 1.500 0 0 1 3 0V11M13 11V5.500a1.500 1.500 0 0 1 3 0V12M16 12V8.500a1.500 1.500 0 0 1 3 0V15c0 4-2.500 6-6 6c-3 0-4.500-1.500-6-4l-2.500-4c-.8-1.500 1-2.500 2-1.500L7 13",
        move: "M12 3v18M3 12h18M9.500 5.500L12 3l2.500 2.500M9.500 18.500L12 21l2.500-2.500M5.500 9.500L3 12l2.500 2.500M18.500 9.500L21 12l-2.500 2.500", reveal: "M15 4L8 12M8 12c-3-1-4 2-5 5c3.500 .5 7-1 6-4M17 13v8M13 17h8", hide: "M15 4L8 12M8 12c-3-1-4 2-5 5c3.500 .5 7-1 6-4M13 17h8",
        eraser: "M9 19L4 14L14 4l6 6l-9 9zM9 9l6 6M9 19h11", heal: "M5 13l8-8a4.200 4.200 0 0 1 6 6l-8 8a4.200 4.200 0 0 1-6-6zM10.500 12h.1M13.500 12h.1M12 10.500h.1M12 13.500h.1", clone: "M9 13c1.500-3-.5-4-.5-6a3.500 3.500 0 0 1 7 0c0 2-2 3-.5 6M5 13h14v4H5zM5 20.500h14",
        tone: "M12 3c4 5 6 8 6 11a6 6 0 0 1-12 0c0-3 2-6 6-11M9 14a3 3 0 0 0 3 3", texture: "M6 6h.1M12 6h.1M18 6h.1M9 10h.1M15 10h.1M6 14h.1M12 14h.1M18 14h.1M9 18h.1M15 18h.1", dodge: "M12 8a4 4 0 1 0 0 8a4 4 0 0 0 0-8M12 2.500v2M12 19.500v2M2.500 12h2M19.500 12h2M5.300 5.300l1.400 1.400M17.300 17.300l1.400 1.400M5.300 18.700l1.400-1.400M17.300 6.700l1.400-1.400", burn: "M19 14.500A8 8 0 0 1 9.500 5a8 8 0 1 0 9.500 9.500",
        invert: "M4 5h16v14H4z", white: "M4 5h16v14H4z", black: "M4 5h16v14H4z", overlay: "M4 5h16v14H4zM4 12l7-7M4 18l13-13M9 19L20 8M15 19l5-5", maskonly: "M4 5h16v14H4zM12 8.500a3.500 3.500 0 1 0 0 7a3.500 3.500 0 0 0 0-7", link: "M10 14a4 4 0 0 0 5.700 0l3-3a4 4 0 0 0-5.700-5.700l-1 1M14 10a4 4 0 0 0-5.700 0l-3 3a4 4 0 0 0 5.700 5.700l1-1", history: "M4 12a8 8 0 1 0 2.500-5.800L4 8.500M4 4v4.500h4.500M12 8v4.500l3 2",
        brush: "M19 4L10 14M10 14c-3-1-4 2-6 5c4 1 8 0 7-4" })
    readonly property var solid: ({ invert: "M4 5h8v14H4z", black: "M4 5h16v14H4z", maskonly: "M12 8.500a3.500 3.500 0 1 0 0 7a3.500 3.500 0 0 0 0-7" }) // wypełnione części
    width: 20; height: 20; onColorChanged: requestPaint(); onNameChanged: requestPaint()
    onPaint: { const x = getContext("2d"); x.reset(); x.scale(width / 24, height / 24); x.strokeStyle = color; x.lineWidth = 1.6; x.lineCap = "round"; x.lineJoin = "round"; x.path = paths[name] || ""; x.stroke(); if (solid[name]) { x.fillStyle = color; x.path = solid[name]; x.fill() } }
}
