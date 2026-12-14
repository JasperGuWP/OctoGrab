#include <core/secretsettings.h>

#include <QSettings>
#include <windows.h>
#include <dpapi.h>

namespace octograb {

bool writeSecret(QSettings &settings, const QString &key, const QString &value)
{
    if (value.isEmpty()) {
        settings.remove(key);
    } else {
        QByteArray bytes = value.toUtf8();
        DATA_BLOB input{static_cast<DWORD>(bytes.size()), reinterpret_cast<BYTE *>(bytes.data())};
        DATA_BLOB output{};
        const BOOL ok = CryptProtectData(&input, nullptr, nullptr, nullptr, nullptr,
                                         CRYPTPROTECT_UI_FORBIDDEN, &output);
        SecureZeroMemory(bytes.data(), bytes.size());
        if (!ok)
            return false;
        settings.setValue(key, QByteArray(reinterpret_cast<const char *>(output.pbData),
                                         output.cbData));
        LocalFree(output.pbData);
    }
    settings.sync();
    return settings.status() == QSettings::NoError;
}

std::optional<QString> readSecret(QSettings &settings, const QString &key)
{
    const QVariant stored = settings.value(key);
    if (!stored.isValid())
        return QString();
    // 旧版存 QString，DPAPI 密文存 QByteArray。同一键替换，避免遗留明文副本。
    if (stored.metaType().id() == QMetaType::QString) {
        const QString legacy = stored.toString();
        if (!writeSecret(settings, key, legacy))
            return std::nullopt;
        return legacy;
    }
    if (stored.metaType().id() != QMetaType::QByteArray)
        return std::nullopt;

    QByteArray bytes = stored.toByteArray();
    DATA_BLOB input{static_cast<DWORD>(bytes.size()), reinterpret_cast<BYTE *>(bytes.data())};
    DATA_BLOB output{};
    if (!CryptUnprotectData(&input, nullptr, nullptr, nullptr, nullptr,
                            CRYPTPROTECT_UI_FORBIDDEN, &output))
        return std::nullopt;
    const QString value = QString::fromUtf8(reinterpret_cast<const char *>(output.pbData),
                                            output.cbData);
    SecureZeroMemory(output.pbData, output.cbData);
    LocalFree(output.pbData);
    return value;
}

} // namespace octograb
