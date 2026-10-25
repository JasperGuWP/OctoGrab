import QtQuick

// 出处徽章：后端名 + 是否无水印。
// 位置由使用方定（ui.md：固定在元数据行最右端，不跟在标题文字后，否则随标题长短漂移）。
// 还没入库就没有出处可报，整块连占位都不留。
Item {
    id: badge

    property string backendName
    property bool watermarkFree: false

    readonly property bool hasProvenance: backendName.length > 0

    implicitWidth: hasProvenance ? backendChip.width + Theme.space1 + watermarkChip.width : 0
    implicitHeight: Theme.lineHeightMeta + Theme.space1 * 2

    Rectangle {
        id: backendChip

        width: backendLabel.implicitWidth + Theme.space2 * 2
        height: badge.implicitHeight
        radius: Theme.radiusSm
        color: Theme.neutralMuted
        visible: badge.hasProvenance

        Text {
            id: backendLabel

            anchors.centerIn: parent
            // 后端名就是上游项目名（yt-dlp / douyin-downloader / wx_channels_download）：
            // 界面上不翻译成「通用后端」，用户要能拿它去和上游对上。
            text: badge.backendName
            color: Theme.fgMuted
            font.family: Theme.fontFamilyUi
            font.pixelSize: Theme.fontSizeMeta
            font.weight: Theme.fontWeightRegular
            font.contextFontMerging: true
            lineHeightMode: Text.FixedHeight
            lineHeight: Theme.lineHeightMeta
        }
    }

    Rectangle {
        id: watermarkChip

        x: backendChip.width + Theme.space1
        width: watermarkLabel.implicitWidth + Theme.space2 * 2
        height: badge.implicitHeight
        radius: Theme.radiusSm
        // 无水印是 done 那一组（底 + 字），带水印只有 attention.fg 一个字色——契约没给
        // attention.muted，底就退回次要徽章底：带水印是提醒，不该比无水印更跳。
        color: badge.watermarkFree ? Theme.doneMuted : Theme.neutralMuted
        visible: badge.hasProvenance

        Text {
            id: watermarkLabel

            anchors.centerIn: parent
            text: badge.watermarkFree ? qsTr("无水印") : qsTr("带水印")
            color: badge.watermarkFree ? Theme.doneFg : Theme.attentionFg
            font.family: Theme.fontFamilyUi
            font.pixelSize: Theme.fontSizeMeta
            font.weight: Theme.fontWeightRegular
            font.contextFontMerging: true
            lineHeightMode: Text.FixedHeight
            lineHeight: Theme.lineHeightMeta
        }
    }
}
