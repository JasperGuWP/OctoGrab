import QtQuick
import QtQuick.Effects

// 缩略图：异步加载 + 占位骨架 + 下沿进度 overlay + 时长角标。
// source 由模型递「本地优先、远端兜底」的结果（票 21，ADR-0013；翻转票 20 的远端优先）；
// 递进来的图取不到（离线、平台换了地址、封面/首帧还没落盘）就停骨架，不闪白也不留空洞。
Item {
    id: thumbnail

    property url source
    // <0 表示没有可显示的进度（总大小未知或没在下载）：overlay 整条不画。
    property real progress: -1
    property string durationText
    // 播放叠层（v0.3 票 01）：有可播的本地文件时中央一颗 scrim 圆底播放钮。
    // 住在 Thumbnail 里而不是 EntryRow 里：层序要在时长角标之下（角标后声明），
    // 跨父项的 z 序做不到「叠层压图、角标压叠层」。
    property bool playOverlayVisible: false

    signal playOverlayClicked()

    implicitWidth: Theme.thumbnailWidth
    implicitHeight: Theme.thumbnailHeight

    // 占位骨架，同时也是图还没到时垫在底下的那一层。
    Rectangle {
        id: placeholder

        anchors.fill: parent
        radius: Theme.radiusSm
        color: Theme.neutralMuted
    }

    Image {
        id: image

        anchors.fill: parent
        source: thumbnail.source
        // 平台上的图在远端，同步加载会卡住列表滚动。
        asynchronous: true
        fillMode: Image.PreserveAspectCrop
        mipmap: true
        // 自己不上屏：直角会被下面的遮罩切成圆角，直接画就会露出四个直角。
        visible: false
    }

    // 圆角只有 radius.sm 一档（16:9 小图用 8px 会啃掉一圈画面），而 Image 自己没有圆角，
    // 只能拿它当 source、再套一层遮罩。遮罩只取 alpha 通道，颜色是什么无关——取 canvasDefault
    // 是为了不在组件里写字面色值（票 10 的验收项之一）。
    Item {
        id: cornerMask

        anchors.fill: parent
        visible: false
        layer.enabled: true

        Rectangle {
            anchors.fill: parent
            radius: Theme.radiusSm
            color: Theme.canvasDefault
        }
    }

    MultiEffect {
        anchors.fill: parent
        source: image
        maskEnabled: true
        maskSource: cornerMask
    }

    // 进度压在缩略图下沿（ui.md 条目行的密度），衬底是 thumbnail.scrim——
    // 图上压字压条都得先垫一层暗底，不然浅色画面上什么都看不清。
    Rectangle {
        id: progressTrack

        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: Theme.thumbnailProgressThickness
        color: Theme.thumbnailScrim
        visible: thumbnail.progress >= 0
    }

    Rectangle {
        anchors.left: parent.left
        anchors.bottom: parent.bottom
        width: progressTrack.width * Math.max(0, thumbnail.progress)
        height: Theme.thumbnailProgressThickness
        // 进度不补间：ui.md 规定后端推多快就显多快，补间会让速度读数滞后于真实进度。
        color: Theme.accentEmphasis
        visible: thumbnail.progress >= 0
    }

    // 播放叠层（v0.3 票 01，对齐 4KVD+）：常驻显形不依赖 hover——键盘路径由
    // 行尾播放钮兜，叠层是鼠标捷径不是唯一入口。声明在时长角标之前：角标压叠层。
    Rectangle {
        id: playOverlay

        anchors.centerIn: parent
        width: Theme.hitAreaIcon + Theme.space1
        height: Theme.hitAreaIcon + Theme.space1
        radius: width / 2
        color: Theme.thumbnailScrim
        visible: thumbnail.playOverlayVisible

        Text {
            anchors.centerIn: parent
            text: Theme.iconPlay
            font.family: Theme.fontFamilyIcon
            font.pixelSize: Theme.fontSizeSection
            color: Theme.fgOnEmphasis
        }

        MouseArea {
            anchors.fill: parent
            cursorShape: Qt.PointingHandCursor
            onClicked: thumbnail.playOverlayClicked()
        }
    }

    // 时长角标。放在图上而不是元数据行里，元数据行留给作者 / 大小 / 分辨率。
    Rectangle {
        id: durationBadge

        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: Theme.space1
        width: durationLabel.implicitWidth + Theme.space1 * 2
        height: Theme.lineHeightMeta
        radius: Theme.radiusSm
        color: Theme.thumbnailScrim
        visible: thumbnail.durationText.length > 0

        Text {
            id: durationLabel

            anchors.centerIn: parent
            text: thumbnail.durationText
            color: Theme.fgOnEmphasis
            font.pixelSize: Theme.fontSizeMeta
            font.weight: Theme.fontWeightRegular
            // 时长是数字列，取等宽字形才不左右晃。
            font.features: Theme.fontFeaturesTabular
            lineHeightMode: Text.FixedHeight
            lineHeight: Theme.lineHeightMeta
        }
    }
}
