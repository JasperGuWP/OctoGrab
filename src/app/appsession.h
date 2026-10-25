#pragma once

#include <QAbstractItemModel>
#include <QObject>
#include <QString>
#include <QStringList>

#include <QtQml/qqmlregistration.h>

#include <core/applicationservice.h>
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

    // 第一屏的两个用户动作。返回 false 时 notice 里有一句能直接显示的话。
    Q_INVOKABLE bool resolveUrl(const QString &pastedText);
    Q_INVOKABLE bool download(int row, int mediaTypeIndex, int qualityTierIndex);

signals:
    void resolvingChanged();
    void noticeChanged();

private:
    void syncModel();
    void setNotice(const QString &notice);

    QString m_ytdlpPath;
    YtDlpAdapter m_adapter;
    ApplicationService m_service;
    EntryListModel m_model;
    QString m_notice;
};

} // namespace octograb
