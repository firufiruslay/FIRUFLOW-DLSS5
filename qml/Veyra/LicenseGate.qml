// Key activation (LicenseManager.h). Covers the whole window while the build enforces
// activation and this machine has no usable token; 设置 → 许可证 also opens it on purpose
// (to accept newer terms or move to another key), and then it can be closed.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: gate
    anchors.fill: parent
    z: 2000
    readonly property var lic: veyra.license
    property bool manual: false
    readonly property bool required: lic.enforced && !lic.usable
    readonly property bool shown: required || manual
    visible: shown
    function open() { manual = true }
    onShownChanged: if (shown) {
        accept.checked = false
        if (keyField.text.length === 0) keyField.text = lic.storedKey
        if (lic.termsText.length === 0) lic.loadTerms()
        keyField.focusEditor()
    }
    Connections {
        target: gate.lic
        function onActivated() { gate.manual = false }
    }

    Rectangle {
        anchors.fill: parent
        color: Qt.rgba(0, 0, 0, 0.78)
        // Nothing behind the gate takes input while it is up.
        MouseArea { anchors.fill: parent; acceptedButtons: Qt.AllButtons; hoverEnabled: true; onWheel: wheel => wheel.accepted = true }
    }

    Rectangle {
        id: card
        objectName: "videoCover"
        property real coverRadius: 16
        anchors.centerIn: parent
        width: Math.min(620, gate.width - 32)
        height: Math.min(col.implicitHeight + 32, gate.height - 32)
        radius: 16
        color: Theme.dialog
        border.width: 1
        border.color: Theme.stroke2

        ColumnLayout {
            id: col
            anchors.fill: parent
            anchors.margins: 16
            spacing: 12

            RowLayout {
                Layout.fillWidth: true
                spacing: 12
                Image { source: Theme.logoImage; sourceSize.width: 40; fillMode: Image.PreserveAspectFit }
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2
                    Text {
                        text: qsTr("激活 FIRUFLOW DLSS5")
                        color: Theme.t1
                        font.family: Theme.fontUi
                        font.pixelSize: Theme.fsH2
                        font.weight: Font.DemiBold; font.variableAxes: Theme.axesDemiBold
                    }
                    Text {
                        Layout.fillWidth: true
                        text: gate.lic.state === "locked" && gate.lic.storedKey.length > 0
                              ? qsTr("这台电脑的激活已失效。请重新激活，或换一个密钥。")
                              : qsTr("输入你收到的密钥。每个密钥只能在有限数量的电脑上使用。")
                        color: Theme.t2
                        font.family: Theme.fontUi
                        font.pixelSize: Theme.fsBody
                        wrapMode: Text.WordWrap
                    }
                }
            }

            DialogTextField {
                id: keyField
                Layout.fillWidth: true
                placeholder: "FIRU-XXXX-XXXX-XXXX-XXXX"
            }

            Text {
                text: qsTr("条款和条件")
                color: Theme.t1
                font.family: Theme.fontUi
                font.pixelSize: Theme.fsBody
                font.weight: Font.DemiBold; font.variableAxes: Theme.axesDemiBold
            }
            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.minimumHeight: 120
                Layout.preferredHeight: 220
                radius: 9
                color: Qt.rgba(1, 1, 1, 0.03)
                border.width: 1
                border.color: Theme.stroke
                Flickable {
                    id: terms
                    anchors.fill: parent
                    anchors.margins: 10
                    contentWidth: width
                    contentHeight: termsText.height
                    clip: true
                    boundsBehavior: Flickable.StopAtBounds
                    ScrollBar.vertical: VScrollBar { wide: true }
                    Text {
                        id: termsText
                        width: terms.width - 12
                        text: gate.lic.termsLoading ? qsTr("正在加载条款…")
                              : gate.lic.termsText.length > 0 ? gate.lic.termsText
                              : qsTr("无法加载条款。请检查网络后重试。")
                        color: Theme.t2
                        font.family: Theme.fontUi
                        font.pixelSize: Theme.fsSmall
                        wrapMode: Text.WordWrap
                    }
                }
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: 10
                VSwitch { id: accept; onToggled: c => checked = c }
                Text {
                    Layout.fillWidth: true
                    text: qsTr("我已阅读并接受条款和条件")
                    color: Theme.t1
                    font.family: Theme.fontUi
                    font.pixelSize: Theme.fsBody
                    wrapMode: Text.WordWrap
                    TapHandler { onTapped: accept.checked = !accept.checked }
                }
                VButton {
                    text: qsTr("重新加载条款")
                    ghost: true
                    visible: !gate.lic.termsLoading && gate.lic.termsText.length === 0
                    onClicked: gate.lic.loadTerms()
                }
            }

            Text {
                Layout.fillWidth: true
                visible: gate.lic.error.length > 0
                text: gate.lic.error
                color: Theme.err
                font.family: Theme.fontUi
                font.pixelSize: Theme.fsBody
                wrapMode: Text.WordWrap
            }
            Repeater {
                model: gate.lic.devices
                delegate: Text {
                    Layout.fillWidth: true
                    text: "• " + (modelData.name || qsTr("未命名电脑")) + "  —  " + qsTr("最后使用：") + String(modelData.last_seen || "").slice(0, 10)
                    color: Theme.t2
                    font.family: Theme.fontUi
                    font.pixelSize: Theme.fsSmall
                    elide: Text.ElideRight
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                VButton {
                    text: qsTr("在浏览器中打开条款")
                    ghost: true
                    onClicked: Qt.openUrlExternally(gate.lic.termsUrl)
                }
                Item { Layout.fillWidth: true }
                VButton {
                    text: gate.required ? qsTr("退出") : qsTr("关闭")
                    onClicked: gate.required ? Qt.quit() : (gate.manual = false)
                }
                VButton {
                    text: gate.lic.busy ? qsTr("正在激活…") : qsTr("激活")
                    primary: true
                    enabled: accept.checked && !gate.lic.busy && gate.lic.termsVersion.length > 0
                             && keyField.text.trim().length >= 16
                    onClicked: gate.lic.activate(keyField.text)
                }
            }
        }
    }
}
