#pragma once

#include <QAbstractItemModel>
#include <QObject>
#include <QString>
#include <QStringList>

#include <QtQml/qqmlregistration.h>

#include <core/applicationservice.h>
#include <core/douyinadapter.h>
#include <core/ytdlpadapter.h>

#include "entrylistmodel.h"

namespace octograb {

// QML 面前的那一层：把应用服务层的用户动作与媒体库状态翻译成属性、模型与可调用方法。
// 只有这一个类型链接 Qml——core 与 EntryListModel 都只依赖 QtCore，所以能在无 GUI 的测试里跑。
class AppSession : public QObject
{
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(QAbstractItemModel *entries READ entries CONSTANT)
    Q_PROPERTY(bool resolving READ resolving NOTIFY resolvingChanged)
    // 粘贴框下面那一行内联提示。ui.md：用户能就地修复的走内联，文案两句封顶。
    Q_PROPERTY(QString notice READ notice NOTIFY noticeChanged)
    Q_PROPERTY(QString libraryDirectory READ libraryDirectory CONSTANT)
    Q_PROPERTY(QString ytdlpPath READ ytdlpPath CONSTANT)
    Q_PROPERTY(bool ytdlpReady READ ytdlpReady CONSTANT)
    Q_PROPERTY(QStringList mediaTypeLabels READ mediaTypeLabels CONSTANT)
    Q_PROPERTY(QStringList qualityTierLabels READ qualityTierLabels CONSTANT)
    Q_PROPERTY(int defaultMediaTypeIndex READ defaultMediaTypeIndex CONSTANT)
    Q_PROPERTY(int defaultQualityTierIndex READ defaultQualityTierIndex CONSTANT)
    // 媒体库的分类 tabs 与搜索（票 03）。过滤本身发生在模型里，这一层只递下标与文本：
    // 界面认下标、核心认枚举，两者的翻译表在 EntryListModel 里，改一边不会漏另一边。
    Q_PROPERTY(QStringList categoryLabels READ categoryLabels CONSTANT)
    Q_PROPERTY(int categoryIndex READ categoryIndex NOTIFY categoryIndexChanged)
    Q_PROPERTY(QString searchText READ searchText NOTIFY searchTextChanged)

public:
    explicit AppSession(QObject *parent = nullptr);

    QAbstractItemModel *entries();
    bool resolving() const;
    QString notice() const;
    QString libraryDirectory() const;
    QString ytdlpPath() const;
    bool ytdlpReady() const;
    QStringList mediaTypeLabels() const;
    QStringList qualityTierLabels() const;
    int defaultMediaTypeIndex() const;
    int defaultQualityTierIndex() const;
    QStringList categoryLabels() const;
    int categoryIndex() const;
    QString searchText() const;

    // 第一屏的两个用户动作。返回 false 时 notice 里有一句能直接显示的话。
    Q_INVOKABLE bool resolveUrl(const QString &pastedText);
    Q_INVOKABLE bool download(int row, int mediaTypeIndex, int qualityTierIndex);

    // 覆盖：用户在出处那一格换选了后端（ui.md 屏幕骨架 2）。下标是那一行的 backendChoices
    // 里的位置，界面只递下标、不递后端名——名字是显示用的，认后端要靠 id。
    Q_INVOKABLE void setBackendChoice(int row, int choice);

    // 媒体库的浏览与操作（票 03）。
    Q_INVOKABLE void setCategoryIndex(int index);
    Q_INVOKABLE void setSearchText(const QString &text);
    Q_INVOKABLE void play(int row);
    Q_INVOKABLE void openContainingFolder(int row);
    // 删除是破坏性动作，确认对话框在界面上（ui.md：需要确认的走对话框）；
    // 能走到这里就是已经确认过了。认条目用库路径而不是行号：对话框开着的时候
    // 模型可能重排，行号会指错人。删不掉时返回 false 并在 notice 里说一句。
    Q_INVOKABLE bool removeEntry(const QString &libraryPath);

signals:
    void resolvingChanged();
    void noticeChanged();
    void categoryIndexChanged();
    void searchTextChanged();

private:
    void syncModel();
    void setNotice(const QString &notice);

    QString m_ytdlpPath;
    YtDlpAdapter m_adapter;
    DouyinAdapter m_douyinAdapter;
    ApplicationService m_service;
    EntryListModel m_model;
    QString m_notice;
    int m_categoryIndex = EntryListModel::defaultCategoryIndex();
    QString m_searchText;
};

} // namespace octograb
