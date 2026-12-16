import QtQml

// Shared private presentation boundary. Main and the native worker witness
// use the same host. It neither owns an audio endpoint nor issues grants.
QtObject {
    id: root
    property bool masteringWorkspace: false
    property bool monitorExclusive: false
    property bool pairedAuditionActive: false
    readonly property var model: storage.model
    readonly property bool attached: !!model && model.attached === true
    readonly property QtObject storage: QtObject { property var model: null }

    function setReview(candidate) {
        if (candidate === model) return true
        if (attached) return false
        if (candidate !== null && (masteringWorkspace || monitorExclusive || pairedAuditionActive
            || candidate.attached !== true || candidate.available !== true
            || typeof candidate.bindingKey !== "string" || candidate.bindingKey.length === 0)) return false
        storage.model = candidate
        return true
    }
}
