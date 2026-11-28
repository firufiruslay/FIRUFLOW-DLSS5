#include "veyra/ui/LicenseManager.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QEventLoop>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSysInfo>
#include <QTimeZone>
#include <QUrl>
#include <memory>
#include <openssl/evp.h>
#include <windows.h>

#ifndef VEYRA_LICENSE_PUBLIC_KEY
#define VEYRA_LICENSE_PUBLIC_KEY ""
#endif
#ifndef VEYRA_LICENSE_SERVER
#define VEYRA_LICENSE_SERVER ""
#endif

namespace veyra::ui {
namespace {

constexpr int kTimeoutMs = 15000;
constexpr int kRenewEveryMs = 6 * 60 * 60 * 1000;

QByteArray publicKey() { return QByteArray::fromHex(QByteArrayLiteral(VEYRA_LICENSE_PUBLIC_KEY)); }

QString server() { return QStringLiteral(VEYRA_LICENSE_SERVER); }

bool verifySignature(const QByteArray& message, const QByteArray& signature) {
    const auto key = publicKey();
    if (key.size() != 32 || signature.size() != 64) return false;
    std::unique_ptr<EVP_PKEY, decltype(&EVP_PKEY_free)> pkey(
        EVP_PKEY_new_raw_public_key(EVP_PKEY_ED25519, nullptr,
            reinterpret_cast<const unsigned char*>(key.constData()), size_t(key.size())),
        EVP_PKEY_free);
    std::unique_ptr<EVP_MD_CTX, decltype(&EVP_MD_CTX_free)> ctx(EVP_MD_CTX_new(), EVP_MD_CTX_free);
    return pkey && ctx
        && EVP_DigestVerifyInit(ctx.get(), nullptr, nullptr, nullptr, pkey.get()) == 1
        && EVP_DigestVerify(ctx.get(), reinterpret_cast<const unsigned char*>(signature.constData()), size_t(signature.size()),
               reinterpret_cast<const unsigned char*>(message.constData()), size_t(message.size())) == 1;
}

QByteArray fromBase64Url(const QByteArray& text) {
    return QByteArray::fromBase64(text, QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals);
}

} // namespace

LicenseManager::LicenseManager(std::filesystem::path dataDir, QObject* parent)
    : QObject(parent), file_(std::move(dataDir) / L"license.v1.json") {
    load();
    evaluate();
    renewTimer_.setInterval(kRenewEveryMs);
    connect(&renewTimer_, &QTimer::timeout, this, &LicenseManager::renew);
    if (enforced() && !key_.isEmpty()) {
        renewTimer_.start();
        // Not at once: startup already has enough going on, and the token is still valid offline.
        QTimer::singleShot(3000, this, &LicenseManager::renew);
    }
}

LicenseManager::~LicenseManager() = default;

bool LicenseManager::enforced() const { return publicKey().size() == 32 && !server().isEmpty(); }

QString LicenseManager::termsUrl() const { return server() + QStringLiteral("/terminos"); }

QString LicenseManager::keyHint() const {
    return key_.size() >= 4 ? QStringLiteral("FIRU-…-") + key_.right(4).toUpper() : QString{};
}

int LicenseManager::graceDaysLeft() const {
    if (state_ != QLatin1String("grace") || !expiresAt_.isValid()) return 0;
    const auto end = expiresAt_.addDays(kGraceDays);
    return int(std::max<qint64>(0, (QDateTime::currentDateTimeUtc().secsTo(end) + 86399) / 86400));
}

QString LicenseManager::machineHash() {
    wchar_t guid[64] = {};
    DWORD size = sizeof(guid);
    QString id;
    // The 64-bit view: a 32-bit process would otherwise read the WOW64 copy, which differs.
    if (RegGetValueW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Cryptography", L"MachineGuid",
            RRF_RT_REG_SZ | RRF_SUBKEY_WOW6464KEY, nullptr, guid, &size) == ERROR_SUCCESS) {
        id = QString::fromWCharArray(guid);
    } else {
        id = QString::fromUtf8(QSysInfo::machineUniqueId());
    }
    QCryptographicHash hash(QCryptographicHash::Sha256);
    hash.addData(QByteArrayLiteral("FIRUFLOW-DLSS5/license/v1\n"));
    hash.addData(id.trimmed().toLower().toUtf8());
    return QString::fromLatin1(hash.result().toHex());
}

bool LicenseManager::keyLooksValid(const QString& key) {
    // The server owns the real check (including the check character); this only keeps an
    // obviously incomplete key from costing a request.
    static const QRegularExpression shape(QStringLiteral("^(FIRU)?[0-9A-Z]{16}$"));
    QString s = key.toUpper();
    s.remove(QRegularExpression(QStringLiteral("[\\s-]")));
    return shape.match(s).hasMatch();
}

void LicenseManager::load() {
    QFile file(QString::fromStdWString(file_.wstring()));
    if (!file.open(QIODevice::ReadOnly)) return;
    const auto o = QJsonDocument::fromJson(file.read(64 * 1024)).object();
    key_ = o.value(QStringLiteral("key")).toString();
    token_ = o.value(QStringLiteral("token")).toString().toLatin1();
    termsAccepted_ = o.value(QStringLiteral("terms")).toString();
    seats_ = o.value(QStringLiteral("seats")).toInt();
    used_ = o.value(QStringLiteral("used")).toInt();
    lastRenewal_ = QDateTime::fromString(o.value(QStringLiteral("lastRenewal")).toString(), Qt::ISODate);
}

void LicenseManager::save() const {
    QJsonObject o{
        {QStringLiteral("key"), key_},
        {QStringLiteral("token"), QString::fromLatin1(token_)},
        {QStringLiteral("terms"), termsAccepted_},
        {QStringLiteral("seats"), seats_},
        {QStringLiteral("used"), used_},
        {QStringLiteral("lastRenewal"), lastRenewal_.toString(Qt::ISODate)},
    };
    std::error_code ec;
    std::filesystem::create_directories(file_.parent_path(), ec);
    QSaveFile file(QString::fromStdWString(file_.wstring()));
    if (file.open(QIODevice::WriteOnly)) {
        file.write(QJsonDocument(o).toJson(QJsonDocument::Indented));
        file.commit();
    }
}

bool LicenseManager::acceptToken(const QByteArray& token) {
    const auto parts = token.split('.');
    if (parts.size() != 2 || !verifySignature(parts[0], fromBase64Url(parts[1]))) return false;
    const auto claims = QJsonDocument::fromJson(fromBase64Url(parts[0])).object();
    if (claims.value(QStringLiteral("v")).toInt() != 1
        || claims.value(QStringLiteral("mh")).toString() != machineHash()) return false;
    const auto exp = qint64(claims.value(QStringLiteral("exp")).toDouble());
    if (exp <= 0) return false;
    expiresAt_ = QDateTime::fromSecsSinceEpoch(exp, QTimeZone::UTC);
    return true;
}

void LicenseManager::evaluate() {
    if (!token_.isEmpty() && acceptToken(token_)) {
        const auto now = QDateTime::currentDateTimeUtc();
        if (now <= expiresAt_) state_ = QStringLiteral("active");
        else if (now <= expiresAt_.addDays(kGraceDays)) state_ = QStringLiteral("grace");
        else state_ = QStringLiteral("locked");
    } else {
        expiresAt_ = {};
        state_ = key_.isEmpty() ? QStringLiteral("none") : QStringLiteral("locked");
    }
    emit changed();
}

void LicenseManager::post(const QString& path, const QJsonObject& body,
                          std::function<void(int, const QJsonObject&, bool)> done) {
    QNetworkRequest request(QUrl(server() + path));
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    request.setRawHeader("User-Agent", "FIRUFLOW-DLSS5-License");
    request.setTransferTimeout(kTimeoutMs);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    auto* reply = network_.post(request, QJsonDocument(body).toJson(QJsonDocument::Compact));
    pending_ = reply;
    emit changed();
    connect(reply, &QNetworkReply::finished, this, [this, reply, done = std::move(done)] {
        reply->deleteLater();
        if (pending_ == reply) pending_ = nullptr;
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const auto json = QJsonDocument::fromJson(reply->read(64 * 1024)).object();
        done(status, json, status == 0);
        emit changed();
    });
}

QString LicenseManager::messageFor(const QString& code, int status) const {
    if (status == 0) return tr("无法连接授权服务器，请检查网络后重试");
    if (code == QLatin1String("invalid_key")) return tr("密钥格式不正确，请检查是否完整");
    if (code == QLatin1String("unknown_key")) return tr("这个密钥不存在");
    if (code == QLatin1String("revoked")) return tr("这个密钥已被撤销");
    if (code == QLatin1String("seats_full")) return tr("这个密钥的设备数已满。请先在另一台电脑上释放，或联系发放密钥的人");
    if (code == QLatin1String("terms_not_accepted")) return tr("条款已更新，请阅读并接受新版本");
    if (code == QLatin1String("too_many_requests")) return tr("尝试次数过多，请几分钟后再试");
    return tr("授权服务器返回错误（%1）").arg(status);
}

void LicenseManager::loadTerms() {
    if (!enforced() || termsReply_) return;
    QNetworkRequest request(QUrl(server() + QStringLiteral("/terminos.txt")));
    request.setTransferTimeout(kTimeoutMs);
    request.setRawHeader("User-Agent", "FIRUFLOW-DLSS5-License");
    termsReply_ = network_.get(request);
    emit termsChanged();
    connect(termsReply_.data(), &QNetworkReply::finished, this, [this, reply = termsReply_.data()] {
        reply->deleteLater();
        termsReply_ = nullptr;
        if (reply->error() == QNetworkReply::NoError) {
            termsText_ = QString::fromUtf8(reply->read(512 * 1024));
            termsVersion_ = QString::fromLatin1(reply->rawHeader("x-terms-version"));
        } else {
            termsText_.clear();
            termsVersion_.clear();
            error_ = messageFor({}, 0);
            emit changed();
        }
        emit termsChanged();
    });
}

void LicenseManager::activate(const QString& key) {
    if (!enforced() || pending_) return;
    if (!keyLooksValid(key)) {
        error_ = messageFor(QStringLiteral("invalid_key"), 400);
        emit changed();
        return;
    }
    if (termsVersion_.isEmpty()) {
        error_ = tr("请先等待条款加载完成并接受");
        emit changed();
        return;
    }
    const QString terms = termsVersion_;
    const QString trimmed = key.trimmed();
    post(QStringLiteral("/api/v1/activate"),
         {{QStringLiteral("key"), trimmed}, {QStringLiteral("machine"), machineHash()},
          {QStringLiteral("name"), QSysInfo::machineHostName()}, {QStringLiteral("terms"), terms}},
         [this, trimmed, terms](int status, const QJsonObject& reply, bool) {
        const auto code = reply.value(QStringLiteral("error")).toString();
        if (status == 200 && acceptToken(reply.value(QStringLiteral("token")).toString().toLatin1())) {
            key_ = trimmed;
            token_ = reply.value(QStringLiteral("token")).toString().toLatin1();
            termsAccepted_ = terms;
            seats_ = reply.value(QStringLiteral("seats")).toInt();
            used_ = reply.value(QStringLiteral("used")).toInt();
            lastRenewal_ = QDateTime::currentDateTimeUtc();
            error_.clear();
            devices_.clear();
            save();
            evaluate();
            renewTimer_.start();
            emit notice(tr("已激活（%1/%2 台设备）").arg(used_).arg(seats_), false);
            emit activated();
            return;
        }
        error_ = messageFor(code, status);
        devices_ = code == QLatin1String("seats_full")
            ? reply.value(QStringLiteral("devices")).toArray().toVariantList() : QVariantList{};
        if (code == QLatin1String("terms_not_accepted")) loadTerms();
        emit changed();
    });
}

void LicenseManager::renew() {
    if (!enforced() || pending_ || key_.isEmpty()) return;
    post(QStringLiteral("/api/v1/activate"),
         {{QStringLiteral("key"), key_}, {QStringLiteral("machine"), machineHash()},
          {QStringLiteral("name"), QSysInfo::machineHostName()}, {QStringLiteral("terms"), termsAccepted_}},
         [this](int status, const QJsonObject& reply, bool networkError) {
        const auto code = reply.value(QStringLiteral("error")).toString();
        if (status == 200 && acceptToken(reply.value(QStringLiteral("token")).toString().toLatin1())) {
            token_ = reply.value(QStringLiteral("token")).toString().toLatin1();
            seats_ = reply.value(QStringLiteral("seats")).toInt();
            used_ = reply.value(QStringLiteral("used")).toInt();
            lastRenewal_ = QDateTime::currentDateTimeUtc();
            error_.clear();
            save();
            evaluate();
            return;
        }
        // Offline is normal: the token keeps working until it expires plus the grace period.
        if (networkError || status >= 500 || code == QLatin1String("too_many_requests")) return;
        error_ = messageFor(code, status);
        if (code == QLatin1String("revoked") || code == QLatin1String("unknown_key")
            || code == QLatin1String("seats_full")) {
            // seats_full on renewal means this machine was released from the admin panel.
            token_.clear();
            save();
            evaluate();
        } else if (code == QLatin1String("terms_not_accepted")) {
            loadTerms();
        }
        emit changed();
    });
}

void LicenseManager::releaseThisMachine() {
    if (!enforced() || pending_ || key_.isEmpty()) {
        emit released(key_.isEmpty());
        return;
    }
    post(QStringLiteral("/api/v1/deactivate"),
         {{QStringLiteral("key"), key_}, {QStringLiteral("machine"), machineHash()}},
         [this](int status, const QJsonObject& reply, bool) {
        const auto code = reply.value(QStringLiteral("error")).toString();
        // A key the server no longer knows has no seat to give back either.
        if (status == 200 || code == QLatin1String("unknown_key")) {
            key_.clear();
            token_.clear();
            seats_ = used_ = 0;
            devices_.clear();
            error_.clear();
            save();
            evaluate();
            renewTimer_.stop();
            emit notice(tr("已释放这台电脑的设备名额"), false);
            emit released(true);
            return;
        }
        error_ = messageFor(code, status);
        emit notice(error_, true);
        emit released(false);
    });
}

int LicenseManager::releaseHeadless(const std::filesystem::path& dataDir) {
    LicenseManager manager(dataDir);
    if (!manager.enforced() || manager.key_.isEmpty()) return 0;
    QEventLoop loop;
    QObject::connect(&manager, &LicenseManager::released, &loop, &QEventLoop::quit);
    QTimer::singleShot(kTimeoutMs + 2000, &loop, &QEventLoop::quit);
    manager.renewTimer_.stop();
    manager.releaseThisMachine();
    loop.exec();
    // Uninstalling must never fail because the server could not be reached.
    return 0;
}

} // namespace veyra::ui
