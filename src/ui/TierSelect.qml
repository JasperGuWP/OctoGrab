import QtQuick

// 档位下拉（领域层，票 06）：工具条上的「类型」与「档位」共用这一份，
// 差别只在喂进来的 labels 与 reasons。
//
// 可用性由外面给，这一层不判断"这是哪一种后端"：结论出自适配器（它才知道自己能把档位
// 翻译成什么后端参数），经服务层与 AppSession 递到这里，与失败原因同一个分工。
ComboBox {
    id: control

    // 工具条专用（类型/档位共用），v0.3 票 02 起内联文字式；设置窗不用这一份。
    inline: true

    // 下拉项的文字。顺序固定，所以模型永不换——换模型会让控件把 currentIndex 复位，
    // 而会话随后改选择时这一层收不到通知，工具条上就会显示一个没人认下的档位。
    property var labels: []
    // 与 labels 同序同长：空串 = 这一档可选，非空 = 灰掉并把这句原因显示在项后面。
    property var reasons: []
    // 附注（v0.3 票 04，解析窗专用）：与 labels 同序同长，灰档原因已在里面占好槽。
    // 不写 = 只用 reasons（主窗工具条照旧，增强只住解析窗）。
    property var details: []
    // 会话认下的那一项。不拿 currentIndex 当接口：用户一选，控件就命令式地写它一次，
    // 绑定当场断掉，而会话之后还可能把选择改掉（灰掉的档要改到能用的档上）。
    property int selected: 0

    signal chosen(int index)

    model: labels
    detailTexts: details.length > 0 ? details : reasons
    disabledItems: reasons.map(function (reason) { return reason.length > 0 })

    currentIndex: selected
    // 两条复位路：selected 变了跟着写；selected 没变（灰掉的项被键盘递上来、会话拒绝了）
    // 就在激活之后写回去，工具条上不会留着一个会话不认的选择。
    onSelectedChanged: if (currentIndex !== selected) currentIndex = selected
    onActivated: function (index) {
        chosen(index)
        if (currentIndex !== selected)
            currentIndex = selected
    }
}
