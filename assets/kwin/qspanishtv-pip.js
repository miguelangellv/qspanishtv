// Script de KWin para la ventana Picture-in-Picture de QSpanishTV.
//
// KWin 6 todavía no expone xx-pip-v1 a Qt, así que la ventana se marca desde
// el propio compositor: siempre visible, sin marco, fuera de la barra de
// tareas y presente en todos los escritorios.

function isPipWindow(client) {
    if (!client) {
        return false;
    }
    var caption = client.caption || "";
    return caption.indexOf("Picture-in-Picture") >= 0
        && caption.indexOf("QSpanishTV") >= 0;
}

function applyPip(client) {
    if (!isPipWindow(client)) {
        return;
    }

    try {
        client.keepAbove = true;
    } catch (e) {}

    try {
        client.skipTaskbar = true;
    } catch (e) {}

    try {
        client.skipPager = true;
    } catch (e) {}

    try {
        client.skipSwitcher = true;
    } catch (e) {}

    try {
        client.onAllDesktops = true;
    } catch (e) {}

    try {
        if (typeof client.noBorder !== "undefined") {
            client.noBorder = true;
        }
    } catch (e) {}
}

function placePip(client) {
    if (!isPipWindow(client)) {
        return;
    }

    try {
        var area = workspace.clientArea(KWin.PlacementArea, client);
        if (!area || area.width <= 0 || area.height <= 0) {
            return;
        }

        var geometry = client.frameGeometry;
        var width = geometry.width;
        var height = geometry.height;
        if (width <= 0 || height <= 0) {
            return;
        }

        var margin = 24;
        var x = area.x + area.width - width - margin;
        var y = area.y + area.height - height - margin;
        if (x < area.x) {
            x = area.x;
        }
        if (y < area.y) {
            y = area.y;
        }

        area.x = x;
        area.y = y;
        area.width = width;
        area.height = height;
        client.frameGeometry = area;
        print("QSpanishTV: PiP colocado en " + x + "," + y);
    } catch (e) {
        print("QSpanishTV: no se pudo colocar el PiP: " + e);
    }
}

function onWindowAdded(client) {
    if (!isPipWindow(client)) {
        return;
    }
    applyPip(client);
    placePip(client);
    print("QSpanishTV: PiP configurado por KWin");
}

function allWindows() {
    var list = null;

    try {
        if (typeof workspace.windowList === "function") {
            list = workspace.windowList();
        }
    } catch (e) {}

    if (!list || list.length === 0) {
        try {
            if (typeof workspace.clientList === "function") {
                list = workspace.clientList();
            }
        } catch (e) {}
    }

    return list || [];
}

function applyToAll() {
    var windows = allWindows();
    for (var i = 0; i < windows.length; ++i) {
        applyPip(windows[i]);
        placePip(windows[i]);
    }
}

applyToAll();

try {
    workspace.windowAdded.connect(onWindowAdded);
} catch (e) {
    try {
        workspace.clientAdded.connect(onWindowAdded);
    } catch (e2) {}
}

try {
    workspace.windowActivated.connect(applyPip);
} catch (e) {
    try {
        workspace.clientActivated.connect(applyPip);
    } catch (e2) {}
}
