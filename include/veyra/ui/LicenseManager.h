#pragma once
#include <QByteArray>
#include <QDateTime>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QTimer>
#include <QVariantList>
#include <filesystem>
#include <functional>

namespace veyra::ui {

// Activation against the FIRUFLOW key server (FIRUFLOW-LICENSES). The server counts how many
// machines each key has activated and signs a token the app verifies offline with the public
// key compiled in. The check is a courtesy measure: the terms (clause 9) let users remove it,
// since the app is GPL-3.0. A build without VEYRA_LICENSE_PUBLIC_KEY does not enforce it.
class LicenseManager final : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool enforced READ enforced CONSTANT)
    Q_PROPERTY(QString state READ state NOTIFY changed)
    Q_PROPERTY(bool usable READ usable NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(QString keyHint READ keyHint NOTIFY changed)
    Q_PROPERTY(QString storedKey READ storedKey NOTIFY changed)
    Q_PROPERTY(int seats READ seats NOTIFY changed)
    Q_PROPERTY(int used READ used NOTIFY changed)
    Q_PROPERTY(QDateTime expiresAt READ expiresAt NOTIFY changed)
    Q_PROPERTY(QDateTime lastRenewal READ lastRenewal NOTIFY changed)
    Q_PROPERTY(int graceDaysLeft READ graceDaysLeft NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)
    Q_PROPERTY(QVariantList devices READ devices NOTIFY changed)
    Q_PROPERTY(QString termsText READ termsText NOTIFY termsChanged)
    Q_PROPERTY(QString termsVersion READ termsVersion NOTIFY termsChanged)
    Q_PROPERTY(bool termsLoading READ termsLoading NOTIFY termsChanged)
    Q_PROPERTY(QString termsUrl READ termsUrl CONSTANT)
public:
    static constexpr int kGraceDays = 14;

    explicit LicenseManager(std::filesystem::path dataDir, QObject* parent = nullptr);
    ~LicenseManager() override;

    bool enforced() const;
    // none: never activated; active: token valid; grace: token expired less than kGraceDays
    // ago; terms: the server asks to accept a newer text; locked: nothing usable.
    QString state() const { return state_; }
    bool usable() const { return !enforced() || state_ == QLatin1String("active") || state_ == QLatin1String("grace"); }
    bool busy() const { return pending_ != nullptr; }
    QString keyHint() const;
    QString storedKey() const { return key_; }
    int seats() const { return seats_; }
    int used() const { return used_; }
    QDateTime expiresAt() const { return expiresAt_; }
    QDateTime lastRenewal() const { return lastRenewal_; }
    int graceDaysLeft() const;
    QString error() const { return error_; }
    QVariantList devices() const { return devices_; }
    QString termsText() const { return termsText_; }
    QString termsVersion() const { return termsVersion_; }
    bool termsLoading() const { return termsReply_ != nullptr; }
    QString termsUrl() const;

    // Fetch the current terms; activate() sends the version fetched here as the accepted one.
    Q_INVOKABLE void loadTerms();
    Q_INVOKABLE void activate(const QString& key);
    // Silent renewal with the stored key; failures only matter once the token runs out.
    Q_INVOKABLE void renew();
    Q_INVOKABLE void releaseThisMachine();

    // For the uninstaller (--release-license): frees this machine's seat and forgets the key.
    // Blocks on its own event loop; returns 0 also when there was nothing to release.
    static int releaseHeadless(const std::filesystem::path& dataDir);

    // SHA-256 of a product salt and Windows' MachineGuid, as lowercase hex. Never the GUID.
    static QString machineHash();
    static bool keyLooksValid(const QString& key);

signals:
    void changed();
    void termsChanged();
    void notice(const QString& message, bool isError);
    void released(bool ok);
    void activated();

private:
    void load();
    void save() const;
    void evaluate();
    bool acceptToken(const QByteArray& token);
    void post(const QString& path, const QJsonObject& body,
              std::function<void(int status, const QJsonObject& reply, bool networkError)> done);
    QString messageFor(const QString& code, int status) const;

    std::filesystem::path file_;
    QNetworkAccessManager network_;
    QPointer<QNetworkReply> pending_, termsReply_;
    QString state_ = QStringLiteral("none");
    QString key_, termsAccepted_, error_, termsText_, termsVersion_;
    QByteArray token_;
    QDateTime expiresAt_, lastRenewal_;
    int seats_ = 0, used_ = 0;
    QVariantList devices_;
    QTimer renewTimer_;
};

} // namespace veyra::ui
