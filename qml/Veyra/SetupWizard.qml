// First-run setup (FIRUFLOW): what this PC's GPU can use, what the public package could not
// carry and where it goes, and the brand look in one click. Shown once (preference
// setupWizardDone); 设置 → 组件与许可 opens it again.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: wizard
    anchors.fill: parent
    z: 1500
    property bool shown: false
    property var report: ({})
    visible: shown
    // The engines a viewer asks about, in the order they matter for the channel's look.
    readonly property var engines: [
        { id: "sr1", name: qsTr("RTX Video 超分辨率") },
        { id: "sr0", name: qsTr("DLSS 超分辨率") },
        { id: "nr2", name: qsTr("NR 画面增强") },
        { id: "vfg", name: qsTr("NVIDIA 补帧（VFG）") },
        { id: "dlss", name: qsTr("DLSS 帧生成") },
        { id: "hdr", name: qsTr("RTX Video HDR") },
        { id: "sr5", name: qsTr("FSR 超分辨率") },
        { id: "fsr3", name: qsTr("FSR 帧生成") },
        { id: "rife", name: qsTr("RIFE 补帧") },
        { id: "nr4", name: qsTr("AMD NR 画面增强") },
        { id: "amdfrc", name: qsTr("AMD 补帧（AMF）") }
    ]
    function open() { refresh(); shown = true }
    function refresh() { report = veyra.setupReport() }
    function finish() {
        veyra.setPreference("setupWizardDone", true)
        shown = false
    }
    Connections {
        target: veyra
        function onEffectCapabilitiesChanged() { if (wizard.shown) wizard.refresh() }
    }

    Rectangle {
        anchors.fill: parent
        color: Qt.rgba(0, 0, 0, 0.6)
        MouseArea { anchors.fill: parent; acceptedButtons: Qt.AllButtons; onWheel: wheel => wheel.accepted = true }
    }

    Rectangle {
        id: card
        objectName: "videoCover"
        property real coverRadius: 16
        anchors.centerIn: parent
        width: Math.min(640, wizard.width - 32)
        height: Math.min(col.implicitHeight + 32, wizard.height - 32)
        radius: 16
        color: Theme.dialog
        border.width: 1
        border.color: Theme.stroke2

        Flickable {
            anchors.fill: parent
            anchors.margins: 16
            contentWidth: width
            contentHeight: col.implicitHeight
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: VScrollBar { wide: true }

            ColumnLayout {
                id: col
                width: parent.width
                spacing: 12

                Text {
                    text: qsTr("欢迎使用 FIRUFLOW DLSS5")
                    color: Theme.t1
                    font.family: Theme.fontUi
                    font.pixelSize: Theme.fsH2
                    font.weight: Font.DemiBold; font.variableAxes: Theme.axesDemiBold
                }
                Text {
                    Layout.fillWidth: true
                    text: qsTr("先看看这台电脑能用哪些功能。")
                    color: Theme.t2
                    font.family: Theme.fontUi
                    font.pixelSize: Theme.fsBody
                    wrapMode: Text.WordWrap
                }

                // --- GPU -------------------------------------------------------
                VGroup {
                    Layout.fillWidth: true
                    VRow {
                        label: qsTr("显卡")
                        hint: wizard.report.gpuFound ? wizard.report.gpu : qsTr("没有找到支持 DirectX 12 的显卡")
                    }
                    VRow {
                        visible: wizard.report.gpuFound === true
                        label: qsTr("驱动版本")
                        hint: wizard.report.driver || qsTr("未知")
                    }
                }
                Text {
                    Layout.fillWidth: true
                    visible: wizard.report.gpuFound === true && wizard.report.rtx !== true
                    text: wizard.report.vendor === "nvidia"
                          ? qsTr("这块 NVIDIA 显卡不是 RTX：DLSS、RTX Video 和 NVIDIA 补帧用不了，FSR、RIFE 和调色可以用。")
                          : wizard.report.vendor === "amd"
                          ? qsTr("AMD 显卡：FSR 超分辨率和补帧、AMD 补帧（AMF）、RIFE 和调色都可以用；DLSS 和 RTX Video 只支持 NVIDIA RTX。AMD NR 用的是 NVIDIA 的模型权重，不能随软件分发。")
                          : qsTr("这不是 NVIDIA RTX 显卡：DLSS、RTX Video 和 NVIDIA 补帧用不了，FSR、RIFE 和调色可以用。")
                    color: Theme.warn
                    font.family: Theme.fontUi
                    font.pixelSize: Theme.fsBody
                    wrapMode: Text.WordWrap
                }

                // --- engines -----------------------------------------------------
                Text {
                    text: qsTr("可用的引擎")
                    color: Theme.t1
                    font.family: Theme.fontUi
                    font.pixelSize: Theme.fsBody
                    font.weight: Font.DemiBold; font.variableAxes: Theme.axesDemiBold
                }
                Repeater {
                    model: wizard.engines
                    delegate: RowLayout {
                        required property var modelData
                        readonly property var cap: veyra.effectCapabilities[modelData.id] || ({})
                        Layout.fillWidth: true
                        spacing: 8
                        VIcon { name: parent.cap.available ? "check" : "x"; color: parent.cap.available ? Theme.ok : Theme.t3; size: 14 }
                        Text {
                            text: modelData.name
                            color: Theme.t1
                            font.family: Theme.fontUi
                            font.pixelSize: Theme.fsBody
                        }
                        Text {
                            Layout.fillWidth: true
                            text: parent.cap.available ? "" : (parent.cap.reason || "")
                            color: Theme.t3
                            font.family: Theme.fontUi
                            font.pixelSize: Theme.fsSmall
                            elide: Text.ElideRight
                        }
                    }
                }

                // --- what the package could not carry ------------------------------
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 8
                    visible: wizard.report.rtx === true && (wizard.report.missingNvidia || []).length > 0
                    Text {
                        Layout.fillWidth: true
                        text: qsTr("有些 NVIDIA 组件不能随软件一起分发。如果你有这些文件，把它们放到下面的位置，然后点「重新检测」：")
                        color: Theme.t2
                        font.family: Theme.fontUi
                        font.pixelSize: Theme.fsBody
                        wrapMode: Text.WordWrap
                    }
                    Repeater {
                        model: wizard.report.missingNvidia || []
                        delegate: Text {
                            required property var modelData
                            Layout.fillWidth: true
                            text: "• " + modelData.file
                            color: Theme.t2
                            font.family: Theme.fontMono || Theme.fontUi
                            font.pixelSize: Theme.fsSmall
                            wrapMode: Text.WrapAnywhere
                        }
                    }
                    RowLayout {
                        spacing: 8
                        VButton { text: qsTr("打开文件夹"); onClicked: veyra.openRuntimeFolder() }
                        VButton { text: qsTr("重新检测"); ghost: true; onClicked: { veyra.rescanEffects(); wizard.refresh() } }
                    }
                }

                // --- the look ----------------------------------------------------
                VGroup {
                    Layout.fillWidth: true
                    VRow {
                        label: qsTr("FIRUFLOW 风格")
                        hint: qsTr("冷色阴影、深黑、柔和高光和更强的纹理。之后可以在「色彩」里调整。")
                        VButton { text: qsTr("一键应用"); primary: true; onClicked: veyra.applyFiruflowStyle() }
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8
                    Item { Layout.fillWidth: true }
                    VButton { text: qsTr("完成"); primary: true; onClicked: wizard.finish() }
                }
            }
        }
    }
}
