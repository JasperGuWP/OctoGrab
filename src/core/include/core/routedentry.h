#pragma once

#include <utility>

#include <QList>

#include <core/mediaentry.h>

namespace octograb {

// 一次解析出来的条目，带上它接下来会怎么走。
//
// 路由信息是这一次解析的属性，不是条目的：同一条内容换一个后端下载，出处就跟着换，
// 所以它不进 MediaEntry、也不进 sidecar——库里记的永远是既成事实。
struct RoutedEntry {
    // 默认构造是给 QHash::value() 用的：它要能造一个「什么都没有」的值出来。
    RoutedEntry() = default;

    // routes 可以空：已入库的条目出处是既成事实，没有可选的后端了。
    RoutedEntry(MediaEntry entry, QList<Provenance> routes = {})
        : entry(std::move(entry)), routes(std::move(routes))
    {
    }

    MediaEntry entry;

    // 这一条目能走的后端，第一个是路由表选定的默认（用户覆盖就是在界面上换选其中一项）。
    // 每项带着那个后端在这个平台上会报的出处，界面在还没下载时照它显示出处那一格；
    // 下载完成后的既成事实覆盖它。已入库的条目这里是空的：出处已经是事实，没有可选的了。
    QList<Provenance> routes;
};

} // namespace octograb
