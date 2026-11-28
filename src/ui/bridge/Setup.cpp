// First-run setup and support (FIRUFLOW): what this PC's GPU can run, where the runtimes the
// public package cannot carry go, and a diagnostics ZIP to attach to a support request.
#include "../QmlPlayerBridge_p.h"
#include "veyra/RuntimePaths.h"
#include "veyra/ui/LicenseManager.h"

#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QProcess>
#include <QStandardPaths>
#include <QSysInfo>
#include <QTemporaryDir>
#include <QUrl>
#include <dxgi1_6.h>
#include <wrl/client.h>

namespace veyra::ui {
namespace {

// The user-mode driver version DXGI reports for the adapter the engine uses. NVIDIA's own
// numbering ("560.94") is the last five digits of it; other vendors keep the four parts.
QString adapterDriverVersion(const DXGI_ADAPTER_DESC1& want) {
    Microsoft::WRL::ComPtr<IDXGIFactory1> factory;
    if (FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&factory)))) return {};
    for (UINT i = 0;; ++i) {
        Microsoft::WRL::ComPtr<IDXGIAdapter1> adapter;
        if (factory->EnumAdapters1(i, &adapter) == DXGI_ERROR_NOT_FOUND) break;
        DXGI_ADAPTER_DESC1 d{};
        if (FAILED(adapter->GetDesc1(&d)) || d.AdapterLuid.LowPart != want.AdapterLuid.LowPart
            || d.AdapterLuid.HighPart != want.AdapterLuid.HighPart) continue;
        LARGE_INTEGER umd{};
        if (FAILED(adapter->CheckInterfaceSupport(__uuidof(IDXGIDevice), &umd))) return {};
        const auto q = uint64_t(umd.QuadPart);
        const unsigned a = unsigned(q >> 48), b = unsigned(q >> 32 & 0xffff), c = unsigned(q >> 16 & 0xffff), dd = unsigned(q & 0xffff);
        if (d.VendorId == 0x10DE) {
            const unsigned digits = (c % 10) * 10000 + dd;
            return QStringLiteral("%1.%2").arg(digits / 100).arg(digits % 100, 2, 10, QLatin1Char('0'));
        }
        return QStringLiteral("%1.%2.%3.%4").arg(a).arg(b).arg(c).arg(dd);
    }
    return {};
}

// The NVIDIA files the public package leaves out, by the capability that needs each one.
struct MissingRuntime { const char* capability; const char* file; };
constexpr MissingRuntime kNvidiaRuntimes[] = {
    {"nr2", "nr-ampere/nvngx_dlssnr.dll"},
    {"nr3", "nr-original/nvngx_dlssnr.dll"},
    {"sr0", "nvngx_dlss.dll"},
    {"sr1", "nvngx_vsr.dll"},
    {"dlss", "nvngx_dlssg.dll"},
    {"hdr", "nvngx_truehdr.dll"},
};

QByteArray tail(const QString& path, qint64 limit) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) return {};
    if (file.size() > limit) file.seek(file.size() - limit);
    return file.read(limit);
}

} // namespace

QVariantMap QmlPlayerBridge::setupReport() const {
    QVariantMap out;
    const auto* d = engineAdapterDesc();
    out["gpuFound"] = d != nullptr;
    if (d) {
        out["gpu"] = QString::fromWCharArray(d->Description).trimmed();
        out["vendor"] = d->VendorId == 0x10DE ? QStringLiteral("nvidia") : d->VendorId == 0x1002 ? QStringLiteral("amd")
                      : d->VendorId == 0x8086 ? QStringLiteral("intel") : QStringLiteral("other");
        out["driver"] = adapterDriverVersion(*d);
        const auto gpu = effectGpu();
        out["rtx"] = gpu.vendor == 0x10DE && gpu.rtx;
    }
    const auto dir = runtime::localRuntimeDirectory();
    out["runtimeDirectory"] = QString::fromStdWString(dir.wstring());
    const auto caps = currentEffectCapabilities();
    QVariantList missing;
    for (const auto& r : kNvidiaRuntimes) {
        if (caps.value(QString::fromLatin1(r.capability)).toMap().value("available").toBool()) continue;
        missing << QVariantMap{{"capability", QString::fromLatin1(r.capability)},
                               {"file", QString::fromStdWString((dir / r.file).make_preferred().wstring())}};
    }
    out["missingNvidia"] = missing;
    return out;
}

void QmlPlayerBridge::rescanEffects() {
    (void)currentEffectCapabilities(true);
    emit effectCapabilitiesChanged();
    emit fgChoicesChanged();
}

void QmlPlayerBridge::openRuntimeFolder() {
    const auto dir = runtime::localRuntimeDirectory();
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    if (!QDesktopServices::openUrl(QUrl::fromLocalFile(QString::fromStdWString(dir.wstring()))))
        emit notice(tr("无法打开文件夹"), true);
}

void QmlPlayerBridge::exportDiagnostics() {
    const auto stamp = QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmm"));
    const auto suggested = QDir(QStandardPaths::writableLocation(QStandardPaths::DesktopLocation))
                               .filePath(QStringLiteral("FIRUFLOW-diagnostico-%1.zip").arg(stamp));
    const auto target = QFileDialog::getSaveFileName(nullptr, tr("导出诊断"), suggested, QStringLiteral("ZIP (*.zip)"));
    if (target.isEmpty()) return;

    QTemporaryDir staging;
    if (!staging.isValid()) { emit notice(tr("无法导出诊断"), true); return; }
    const QDir out(staging.path());

    // Everything a support reply asks for first. The activation key itself stays out.
    QStringList lines;
    lines << QStringLiteral("FIRUFLOW DLSS5 %1").arg(version());
    lines << QStringLiteral("Windows: %1 (%2)").arg(QSysInfo::prettyProductName(), QSysInfo::kernelVersion());
    const auto setup = setupReport();
    lines << QStringLiteral("GPU: %1 · vendor %2 · driver %3")
                 .arg(setup.value("gpu").toString(), setup.value("vendor").toString(), setup.value("driver").toString());
    lines << QStringLiteral("Runtime directory: %1").arg(setup.value("runtimeDirectory").toString());
    if (auto* lic = qobject_cast<LicenseManager*>(license_)) {
        lines << QStringLiteral("License: enforced=%1 state=%2 seats=%3/%4 expires=%5")
                     .arg(lic->enforced()).arg(lic->state()).arg(lic->used()).arg(lic->seats())
                     .arg(lic->expiresAt().toString(Qt::ISODate));
    }
    lines << QString{} << QStringLiteral("[Engines]");
    const auto caps = currentEffectCapabilities(true);
    for (auto it = caps.constBegin(); it != caps.constEnd(); ++it) {
        const auto cap = it.value().toMap();
        lines << QStringLiteral("%1: %2%3").arg(it.key(), cap.value("available").toBool() ? QStringLiteral("available") : QStringLiteral("unavailable"),
                                               cap.value("reason").toString().isEmpty() ? QString{} : QStringLiteral(" — ") + cap.value("reason").toString());
    }
    lines << QString{} << QStringLiteral("[Components]");
    for (const auto& c : readComponentList()) {
        const auto m = c.toMap();
        lines << QStringLiteral("%1 %2 %3").arg(m.value("name").toString(), m.value("version").toString(), m.value("path").toString());
    }
    lines << QString{} << QStringLiteral("[Playback]") << diagnosticsReport();
    QFile report(out.filePath(QStringLiteral("diagnostico.txt")));
    if (report.open(QIODevice::WriteOnly | QIODevice::Text)) report.write(lines.join(QLatin1Char('\n')).toUtf8());
    report.close();

    // The logs, the last failure note and the preferences. Crash dumps stay out: they can run
    // to hundreds of megabytes, and a support request can ask for one specifically.
    const QDir logs(QString::fromStdWString(runtime::logsDirectory().wstring()));
    out.mkdir(QStringLiteral("logs"));
    for (const auto& name : logs.entryList({QStringLiteral("*.log"), QStringLiteral("*.txt")}, QDir::Files)) {
        QFile copy(out.filePath(QStringLiteral("logs/") + name));
        if (copy.open(QIODevice::WriteOnly)) copy.write(tail(logs.filePath(name), 16 * 1024 * 1024));
    }
    QFile::copy(QString::fromStdWString(impl_->prefsFile().wstring()), out.filePath(QStringLiteral("qml-preferences.v1.json")));

    QFile::remove(target);
    wchar_t system[MAX_PATH]{};
    GetSystemDirectoryW(system, MAX_PATH);
    // Windows' own bsdtar writes ZIP with -a; the portable updater already relies on it.
    const int code = QProcess::execute(QString::fromWCharArray(system) + QStringLiteral("\\tar.exe"),
        {QStringLiteral("-a"), QStringLiteral("-c"), QStringLiteral("-f"), target, QStringLiteral("-C"), staging.path(), QStringLiteral(".")});
    if (code != 0 || !QFile::exists(target)) { emit notice(tr("无法导出诊断"), true); return; }
    emit notice(tr("诊断已导出：%1").arg(QDir::toNativeSeparators(target)), false);
}

} // namespace veyra::ui

namespace veyra::ui {

// 「FIRUFLOW 风格」: the brand look measured from the channel's reference intro (low key, deep
// blacks that are not lifted, soft highlights, cool blue shadows with orange accents, saturated
// accents, strong texture). Only the selected colour layer changes, in one undoable step; NR,
// SR and frame generation stay as the user set them, since those depend on the GPU.
bool QmlPlayerBridge::applyFiruflowStyle() {
    engine::ColorSettings c;
    c.enabled = true;
    c.exposure = -0.15f;
    c.contrast = 12;
    c.highlights = -20;
    c.shadows = -8;
    c.whites = -5;
    c.blacks = -15;
    c.texture = 20;
    c.clarity = 15;
    c.dehaze = 8;
    c.temperature = -12;
    c.vibrance = 25;
    c.saturation = 5;
    c.grading[0] = {215.f, 25.f, 0.f};   // shadows toward blue
    c.grading[2] = {30.f, 15.f, 0.f};    // highlights toward the fire's orange
    if (!commitColour(c)) return false;
    emit notice(tr("已应用 FIRUFLOW 风格"), false);
    return true;
}

} // namespace veyra::ui
