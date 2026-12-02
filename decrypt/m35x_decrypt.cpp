// Unlocks /data without the firmware vold: key files are only ever read, KeyMint key
// upgrades are refused instead of performed, and nothing is deleted from KeyMint.
// Adapted for Samsung Galaxy M35 5G (m35x, s5e8835) with wrappedkey_v0 support.

#define LOG_TAG "m35x_decrypt"

#include <aidl/android/hardware/security/keymint/BeginResult.h>
#include <aidl/android/hardware/security/keymint/BlockMode.h>
#include <aidl/android/hardware/security/keymint/ErrorCode.h>
#include <aidl/android/hardware/security/keymint/HardwareAuthToken.h>
#include <aidl/android/hardware/security/keymint/HardwareAuthenticatorType.h>
#include <aidl/android/hardware/security/keymint/IKeyMintDevice.h>
#include <aidl/android/hardware/security/keymint/IKeyMintOperation.h>
#include <aidl/android/hardware/security/keymint/KeyParameter.h>
#include <aidl/android/hardware/security/keymint/KeyParameterValue.h>
#include <aidl/android/hardware/security/keymint/KeyPurpose.h>
#include <aidl/android/hardware/security/keymint/PaddingMode.h>
#include <aidl/android/hardware/security/keymint/Tag.h>
#include <android/binder_auto_utils.h>
#include <android/binder_manager.h>
#include <android/binder_process.h>
#include <android/log.h>
#include <openssl/evp.h>
#include <openssl/hmac.h>
#include <openssl/sha.h>
#include <sqlite3.h>

#include <endian.h>
#include <fcntl.h>
#include <linux/dm-ioctl.h>
#include <linux/fs.h>
#include <linux/types.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <sys/sysmacros.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <optional>
#include <string>
#include <vector>

using aidl::android::hardware::security::keymint::BeginResult;
using aidl::android::hardware::security::keymint::BlockMode;
using aidl::android::hardware::security::keymint::ErrorCode;
using aidl::android::hardware::security::keymint::HardwareAuthenticatorType;
using aidl::android::hardware::security::keymint::HardwareAuthToken;
using aidl::android::hardware::security::keymint::IKeyMintDevice;
using aidl::android::hardware::security::keymint::KeyParameter;
using aidl::android::hardware::security::keymint::KeyParameterValue;
using aidl::android::hardware::security::keymint::KeyPurpose;
using aidl::android::hardware::security::keymint::PaddingMode;
using aidl::android::hardware::security::keymint::Tag;

#define LINE(...)                                                    \
    do {                                                             \
        fprintf(stdout, __VA_ARGS__);                                \
        fprintf(stdout, "\n");                                       \
        fflush(stdout);                                              \
        __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__); \
    } while (0)

#define KEY_SPEC_TYPE_IDENTIFIER 2u
#define FSCRYPT_ADD_KEY_FLAG_HW_WRAPPED 0x00000001u
struct fscrypt_key_specifier_local {
    __u32 type;
    __u32 __reserved;
    union {
        __u8 __reserved2[32];
        __u8 descriptor[8];
        __u8 identifier[16];
    } u;
};
struct fscrypt_add_key_arg_local {
    struct fscrypt_key_specifier_local key_spec;
    __u32 raw_size;
    __u32 key_id;
    __u32 __reserved[7];
    __u32 flags;
    __u8 raw[];
};
#define FS_IOC_ADD_ENCRYPTION_KEY_LOCAL _IOWR('f', 23, struct fscrypt_add_key_arg_local)

namespace {

const size_t kGcmNonceLen = 12;
const size_t kGcmTagLen = 16;
const size_t kHashPersonLen = 128;  // SHA512_CBLOCK

#define DATA_ROOT "/tmp/.userdata"
#define FSCRYPT_REFS "/tmp/.fscrypt_refs"
const char* kMetadataKeyDir = "/metadata/vold/metadata_encryption/key";
const char* kSystemDeKeyDir = DATA_ROOT "/unencrypted/key";
const char* kUser0DeKeyDir = DATA_ROOT "/misc/vold/user_keys/de/0";
const char* kUser0CeKeyDir = DATA_ROOT "/misc/vold/user_keys/ce/0/current";
const char* kSpblobDir = DATA_ROOT "/system_de/0/spblob/";
const char* kDmName = "userdata";

enum Exit { OK = 0, FAIL = 1, NEED_CREDENTIAL = 2, BAD_CREDENTIAL = 3, NEEDS_UPGRADE = 4 };

bool readFile(const std::string& path, std::vector<uint8_t>* out) {
    int fd = open(path.c_str(), O_RDONLY | O_CLOEXEC);
    if (fd < 0) return false;
    out->clear();
    uint8_t buf[8192];
    ssize_t n;
    while ((n = read(fd, buf, sizeof(buf))) > 0) out->insert(out->end(), buf, buf + n);
    close(fd);
    return n >= 0;
}

bool exists(const std::string& path) {
    struct stat st;
    return stat(path.c_str(), &st) == 0;
}

std::string hex(const uint8_t* p, size_t n) {
    static const char* d = "0123456789abcdef";
    std::string s;
    s.reserve(n * 2);
    for (size_t i = 0; i < n; i++) {
        s.push_back(d[p[i] >> 4]);
        s.push_back(d[p[i] & 0xf]);
    }
    return s;
}

bool unhex(const std::string& s, std::vector<uint8_t>* out) {
    if (s.size() % 2 != 0) return false;
    auto nib = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    };
    out->clear();
    for (size_t i = 0; i < s.size(); i += 2) {
        int hi = nib(s[i]), lo = nib(s[i + 1]);
        if (hi < 0 || lo < 0) return false;
        out->push_back(static_cast<uint8_t>((hi << 4) | lo));
    }
    return true;
}

std::vector<uint8_t> personalizedHash(const std::string& personalization,
                                      const std::vector<uint8_t>& data) {
    SHA512_CTX c;
    SHA512_Init(&c);
    char person[kHashPersonLen];
    memset(person, 0, sizeof(person));
    memcpy(person, personalization.data(), std::min(personalization.size(), kHashPersonLen));
    SHA512_Update(&c, person, sizeof(person));
    SHA512_Update(&c, data.data(), data.size());
    std::vector<uint8_t> out(SHA512_DIGEST_LENGTH);
    SHA512_Final(out.data(), &c);
    return out;
}

bool swGcmDecrypt(const std::vector<uint8_t>& key32, const std::vector<uint8_t>& nonceCtTag,
                  std::vector<uint8_t>* out) {
    if (key32.size() != 32 || nonceCtTag.size() < kGcmNonceLen + kGcmTagLen) return false;
    const uint8_t* iv = nonceCtTag.data();
    const uint8_t* ct = iv + kGcmNonceLen;
    size_t ctLen = nonceCtTag.size() - kGcmNonceLen - kGcmTagLen;
    const uint8_t* tag = ct + ctLen;
    EVP_CIPHER_CTX* ctx = EVP_CIPHER_CTX_new();
    if (ctx == nullptr) return false;
    out->assign(ctLen, 0);
    int outl = 0, finl = 0;
    bool ok = EVP_DecryptInit_ex(ctx, EVP_aes_256_gcm(), nullptr, nullptr, nullptr) == 1 &&
              EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_SET_IVLEN, kGcmNonceLen, nullptr) == 1 &&
              EVP_DecryptInit_ex(ctx, nullptr, nullptr, key32.data(), iv) == 1 &&
              EVP_DecryptUpdate(ctx, out->data(), &outl, ct, static_cast<int>(ctLen)) == 1 &&
              EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_SET_TAG, kGcmTagLen,
                                  const_cast<uint8_t*>(tag)) == 1 &&
              EVP_DecryptFinal_ex(ctx, out->data() + outl, &finl) == 1;
    EVP_CIPHER_CTX_free(ctx);
    if (ok) out->resize(outl + finl);
    return ok;
}

std::vector<uint8_t> sp800Derive(const std::vector<uint8_t>& key, const std::string& label,
                                 const std::string& context) {
    std::vector<uint8_t> fixed;
    auto be32 = [&](uint32_t v) {
        for (int s = 24; s >= 0; s -= 8) fixed.push_back((v >> s) & 0xff);
    };
    be32(1);
    fixed.insert(fixed.end(), label.begin(), label.end());
    fixed.push_back(0);
    fixed.insert(fixed.end(), context.begin(), context.end());
    be32(static_cast<uint32_t>(context.size()) * 8);
    be32(256);
    uint8_t mac[32];
    unsigned int maclen = sizeof(mac);
    HMAC(EVP_sha256(), key.data(), static_cast<int>(key.size()), fixed.data(), fixed.size(), mac,
         &maclen);
    return std::vector<uint8_t>(mac, mac + maclen);
}

class KeyMint {
  public:
    bool connect() {
        ABinderProcess_setThreadPoolMaxThreadCount(1);
        ABinderProcess_startThreadPool();
        ::ndk::SpAIBinder b(AServiceManager_getService(
                "android.hardware.security.keymint.IKeyMintDevice/default"));
        km_ = IKeyMintDevice::fromBinder(b);
        if (km_ == nullptr) return false;
        int32_t v = 0;
        km_->getInterfaceVersion(&v);
        LINE("KeyMint interface V%d", v);
        return true;
    }

    Exit gcmDecrypt(const std::vector<uint8_t>& keyblob, const std::vector<uint8_t>& appId,
                    const std::vector<uint8_t>& nonceCtTag,
                    const std::optional<HardwareAuthToken>& authToken, std::vector<uint8_t>* out) {
        if (nonceCtTag.size() <= kGcmNonceLen + kGcmTagLen) return FAIL;
        std::vector<uint8_t> nonce(nonceCtTag.begin(), nonceCtTag.begin() + kGcmNonceLen);
        std::vector<uint8_t> body(nonceCtTag.begin() + kGcmNonceLen, nonceCtTag.end());

        std::vector<KeyParameter> params = {
                {Tag::BLOCK_MODE, KeyParameterValue::make<KeyParameterValue::blockMode>(BlockMode::GCM)},
                {Tag::PADDING,
                 KeyParameterValue::make<KeyParameterValue::paddingMode>(PaddingMode::NONE)},
                {Tag::MAC_LENGTH, KeyParameterValue::make<KeyParameterValue::integer>(128)},
                {Tag::NONCE, KeyParameterValue::make<KeyParameterValue::blob>(nonce)},
        };
        if (!appId.empty())
            params.push_back(
                    {Tag::APPLICATION_ID, KeyParameterValue::make<KeyParameterValue::blob>(appId)});

        BeginResult begun;
        auto st = km_->begin(KeyPurpose::DECRYPT, keyblob, params, authToken, &begun);
        if (st.getServiceSpecificError() == static_cast<int32_t>(ErrorCode::KEY_REQUIRES_UPGRADE)) {
            LINE("  KeyMint says KEY_REQUIRES_UPGRADE (OS/patch mismatch); refusing upgrade.");
            return NEEDS_UPGRADE;
        }
        if (!st.isOk() || begun.operation == nullptr) {
            logStatus("begin(DECRYPT)", st);
            return FAIL;
        }
        std::vector<uint8_t> partial, tail;
        st = begun.operation->update(body, authToken, std::nullopt, &partial);
        if (!st.isOk()) {
            logStatus("update", st);
            begun.operation->abort();
            return FAIL;
        }
        st = begun.operation->finish(std::nullopt, std::nullopt, authToken, std::nullopt,
                                     std::nullopt, &tail);
        if (!st.isOk()) {
            logStatus("finish", st);
            return FAIL;
        }
        out->assign(partial.begin(), partial.end());
        out->insert(out->end(), tail.begin(), tail.end());
        return OK;
    }

    Exit exportEphemeral(const std::vector<uint8_t>& storageKeyBlob,
                         std::vector<uint8_t>* ephemeralKey) {
        auto st = km_->convertStorageKeyToEphemeral(storageKeyBlob, ephemeralKey);
        if (st.getServiceSpecificError() == static_cast<int32_t>(ErrorCode::KEY_REQUIRES_UPGRADE)) {
            LINE("  convertStorageKeyToEphemeral: KEY_REQUIRES_UPGRADE; refusing upgrade.");
            return NEEDS_UPGRADE;
        }
        if (!st.isOk()) {
            logStatus("convertStorageKeyToEphemeral", st);
            return FAIL;
        }
        return OK;
    }

  private:
    static void logStatus(const char* what, const ::ndk::ScopedAStatus& st) {
        LINE("  %s: ex=%d serviceSpecific=%d msg=%s", what, st.getExceptionCode(),
             st.getServiceSpecificError(), st.getMessage() ? st.getMessage() : "(none)");
    }

    std::shared_ptr<IKeyMintDevice> km_;
};

Exit retrieveKey(KeyMint& km, const std::string& dir, const std::vector<uint8_t>& secret,
                 std::vector<uint8_t>* key) {
    std::vector<uint8_t> version, secdis, encrypted, blob;
    if (!readFile(dir + "/version", &version) || version != std::vector<uint8_t>{'1'}) {
        LINE("  %s/version missing or not 1", dir.c_str());
        return FAIL;
    }
    if (!readFile(dir + "/encrypted_key", &encrypted)) {
        LINE("  %s/encrypted_key missing", dir.c_str());
        return FAIL;
    }
    std::vector<uint8_t> appId;
    if (exists(dir + "/secdiscardable")) {
        if (!readFile(dir + "/secdiscardable", &secdis)) return FAIL;
        appId = personalizedHash("Android secdiscardable SHA512", secdis);
    }
    appId.insert(appId.end(), secret.begin(), secret.end());

    if (!secret.empty()) {
        std::vector<uint8_t> kek = personalizedHash("Android key wrapping key generation SHA512", appId);
        kek.resize(32);
        if (!swGcmDecrypt(kek, encrypted, key)) {
            LINE("  %s: decrypt with the secret failed", dir.c_str());
            return FAIL;
        }
        return OK;
    }
    if (!readFile(dir + "/keymaster_key_blob", &blob)) {
        LINE("  %s/keymaster_key_blob missing", dir.c_str());
        return FAIL;
    }
    return km.gcmDecrypt(blob, appId, encrypted, std::nullopt, key);
}

bool addFscryptKey(KeyMint& km, const std::vector<uint8_t>& rawOrWrapped, const char* what,
                   const char* ref) {
    bool wrapped = (rawOrWrapped.size() != 64);
    std::vector<uint8_t> keyToInstall = rawOrWrapped;
    if (wrapped) {
        LINE("  %s key is %zuB (wrappedkey_v0), converting to ephemeral...", what,
             rawOrWrapped.size());
        if (km.exportEphemeral(rawOrWrapped, &keyToInstall) != OK) {
            return false;
        }
        LINE("  %s ephemeral key: %zuB", what, keyToInstall.size());
    }
    int dfd = open(DATA_ROOT, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (dfd < 0) {
        LINE("  open(" DATA_ROOT "): %s", strerror(errno));
        return false;
    }
    std::vector<uint8_t> buf(sizeof(fscrypt_add_key_arg_local) + keyToInstall.size(), 0);
    auto* arg = reinterpret_cast<fscrypt_add_key_arg_local*>(buf.data());
    arg->key_spec.type = KEY_SPEC_TYPE_IDENTIFIER;
    arg->raw_size = static_cast<__u32>(keyToInstall.size());
    if (wrapped) arg->flags = FSCRYPT_ADD_KEY_FLAG_HW_WRAPPED;
    memcpy(arg->raw, keyToInstall.data(), keyToInstall.size());
    int rc = ioctl(dfd, FS_IOC_ADD_ENCRYPTION_KEY_LOCAL, arg);
    close(dfd);
    std::fill(keyToInstall.begin(), keyToInstall.end(), 0);
    if (rc != 0) {
        LINE("  FS_IOC_ADD_ENCRYPTION_KEY (%s): %s", what, strerror(errno));
        return false;
    }
    std::string id = hex(arg->key_spec.u.identifier, 16);
    LINE("  %s key installed, id %s", what, id.c_str());
    FILE* f = fopen(FSCRYPT_REFS, "a");
    if (f) {
        fprintf(f, "%s %s\n", ref, id.c_str());
        fclose(f);
    }
    return true;
}

void dmInit(dm_ioctl* io, size_t size, const char* name) {
    memset(io, 0, size);
    io->version[0] = DM_VERSION_MAJOR;
    io->version[1] = DM_VERSION_MINOR;
    io->version[2] = DM_VERSION_PATCHLEVEL;
    io->data_size = size;
    io->data_start = sizeof(dm_ioctl);
    strncpy(io->name, name, sizeof(io->name) - 1);
}

bool createDefaultKeyDevice(const std::vector<uint8_t>& key, const std::string& blkdev,
                            bool wrappedKeyV0, std::string* dmPath) {
    int bfd = open(blkdev.c_str(), O_RDONLY | O_CLOEXEC);
    if (bfd < 0) {
        LINE("  open(%s): %s", blkdev.c_str(), strerror(errno));
        return false;
    }
    uint64_t bytes = 0;
    int rc = ioctl(bfd, BLKGETSIZE64, &bytes);
    close(bfd);
    if (rc != 0) return false;
    uint64_t nrSec = (bytes / 512) & ~7ull;

    std::string params = "aes-xts-plain64 " + hex(key.data(), key.size()) + " 0 " + blkdev +
                         (wrappedKeyV0 ? " 0 4 allow_discards sector_size:4096 iv_large_sectors wrappedkey_v0"
                                       : " 0 3 allow_discards sector_size:4096 iv_large_sectors");

    int ctl = open("/dev/device-mapper", O_RDWR | O_CLOEXEC);
    if (ctl < 0) {
        LINE("  open(/dev/device-mapper): %s", strerror(errno));
        return false;
    }
    std::vector<uint8_t> buf(sizeof(dm_ioctl) + sizeof(dm_target_spec) + params.size() + 8, 0);
    auto* io = reinterpret_cast<dm_ioctl*>(buf.data());

    dmInit(io, buf.size(), kDmName);
    if (ioctl(ctl, DM_DEV_CREATE, io) != 0) {
        LINE("  DM_DEV_CREATE: %s", strerror(errno));
        close(ctl);
        return false;
    }
    dev_t dev = io->dev;

    dmInit(io, buf.size(), kDmName);
    io->target_count = 1;
    auto* spec = reinterpret_cast<dm_target_spec*>(buf.data() + sizeof(dm_ioctl));
    spec->sector_start = 0;
    spec->length = nrSec;
    strncpy(spec->target_type, "default-key", sizeof(spec->target_type) - 1);
    memcpy(buf.data() + sizeof(dm_ioctl) + sizeof(dm_target_spec), params.c_str(), params.size());
    spec->next = sizeof(dm_target_spec) + ((params.size() + 1 + 7) & ~7ul);
    bool ok = ioctl(ctl, DM_TABLE_LOAD, io) == 0;
    if (!ok) LINE("  DM_TABLE_LOAD: %s", strerror(errno));

    if (ok) {
        dmInit(io, buf.size(), kDmName);
        ok = ioctl(ctl, DM_DEV_SUSPEND, io) == 0;
        if (!ok) LINE("  DM_DEV_SUSPEND (resume): %s", strerror(errno));
    }
    if (!ok) {
        dmInit(io, buf.size(), kDmName);
        ioctl(ctl, DM_DEV_REMOVE, io);
        close(ctl);
        return false;
    }
    close(ctl);
    std::fill(params.begin(), params.end(), '\0');

    *dmPath = "/dev/block/dm-" + std::to_string(minor(dev));
    for (int i = 0; i < 50 && !exists(*dmPath); i++) usleep(100000);
    if (!exists(*dmPath) && mknod(dmPath->c_str(), S_IFBLK | 0600, dev) != 0) {
        LINE("  mknod(%s): %s", dmPath->c_str(), strerror(errno));
        return false;
    }
    mkdir("/dev/block/mapper", 0755);
    unlink("/dev/block/mapper/userdata");
    symlink(dmPath->c_str(), "/dev/block/mapper/userdata");
    return true;
}

int cmdMetadata(KeyMint& km, const std::string& blkdev) {
    LINE("===== metadata =====");
    if (exists("/dev/block/mapper/userdata")) {
        LINE("/dev/block/mapper/userdata already exists");
        return OK;
    }
    std::vector<uint8_t> key;
    Exit e = retrieveKey(km, kMetadataKeyDir, {}, &key);
    if (e != OK) return e;
    LINE("retrieved metadata key: %zuB", key.size());

    bool wrapped = (key.size() != 64);
    std::vector<uint8_t> dmKey = key;
    if (wrapped) {
        LINE("converting wrappedkey_v0 metadata key to ephemeral...");
        e = km.exportEphemeral(key, &dmKey);
        std::fill(key.begin(), key.end(), 0);
        if (e != OK) return e;
        LINE("ephemeral metadata key: %zuB", dmKey.size());
    }

    std::string dmPath;
    bool ok = createDefaultKeyDevice(dmKey, blkdev, wrapped, &dmPath);
    std::fill(dmKey.begin(), dmKey.end(), 0);
    if (!ok) return FAIL;
    LINE("dm-default-key %s -> %s", blkdev.c_str(), dmPath.c_str());
    return OK;
}

int cmdDe(KeyMint& km) {
    LINE("===== de =====");
    struct {
        const char* dir;
        const char* what;
        const char* ref;
    } keys[] = {{kSystemDeKeyDir, "system DE", "DK"}, {kUser0DeKeyDir, "user 0 DE", "DE0"}};
    for (auto& k : keys) {
        std::vector<uint8_t> key;
        Exit e = retrieveKey(km, k.dir, {}, &key);
        if (e != OK) return e;
        bool ok = addFscryptKey(km, key, k.what, k.ref);
        std::fill(key.begin(), key.end(), 0);
        if (!ok) return FAIL;
    }
    return OK;
}

bool getProtectorHandle(std::string* handleHex) {
    sqlite3* db = nullptr;
    if (sqlite3_open_v2("file:" DATA_ROOT "/system/locksettings.db?mode=ro&immutable=1", &db,
                        SQLITE_OPEN_READONLY | SQLITE_OPEN_URI, nullptr) != SQLITE_OK) {
        if (db) sqlite3_close(db);
        return false;
    }
    sqlite3_stmt* stmt = nullptr;
    bool ok = false;
    if (sqlite3_prepare_v2(db,
                           "SELECT value FROM locksettings WHERE name='sp-handle' AND user=0",
                           -1, &stmt, nullptr) == SQLITE_OK &&
        sqlite3_step(stmt) == SQLITE_ROW) {
        const char* s = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 0));
        if (s != nullptr) {
            uint64_t v = static_cast<uint64_t>(strtoll(s, nullptr, 10));
            char buf[17];
            snprintf(buf, sizeof(buf), "%016llx", static_cast<unsigned long long>(v));
            *handleHex = buf;
            ok = true;
        }
    }
    sqlite3_finalize(stmt);
    sqlite3_close(db);
    return ok;
}

bool getProtectorKeyBlob(const std::string& handleHex, std::vector<uint8_t>* blob) {
    sqlite3* db = nullptr;
    if (sqlite3_open_v2("file:" DATA_ROOT "/misc/keystore/persistent.sqlite?mode=ro&immutable=1", &db,
                        SQLITE_OPEN_READONLY | SQLITE_OPEN_URI, nullptr) != SQLITE_OK) {
        if (db) sqlite3_close(db);
        return false;
    }
    std::string alias = "synthetic_password_" + handleHex;
    sqlite3_stmt* stmt = nullptr;
    bool ok = false;
    const char* sql =
            "SELECT b.subcomponent_type, b.blob FROM keyentry e "
            "JOIN blobentry b ON b.keyentryid=e.id "
            "WHERE e.alias=? AND b.subcomponent_type IN (1,2)";
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) == SQLITE_OK) {
        sqlite3_bind_text(stmt, 1, alias.c_str(), -1, SQLITE_STATIC);
        while (sqlite3_step(stmt) == SQLITE_ROW) {
            int sub = sqlite3_column_int(stmt, 0);
            const void* data = sqlite3_column_blob(stmt, 1);
            int len = sqlite3_column_bytes(stmt, 1);
            if (data && len > 0 && (sub == 1 || !ok)) {
                const uint8_t* p = reinterpret_cast<const uint8_t*>(data);
                blob->assign(p, p + len);
                ok = true;
                if (sub == 1) break;
            }
        }
    }
    sqlite3_finalize(stmt);
    sqlite3_close(db);
    return ok;
}

enum CredType { CRED_NONE = -1, CRED_PATTERN = 1, CRED_PASSWORD = 3, CRED_PIN = 4 };

bool readPasswordData(const std::string& handleHex, int32_t* credType, int* lN, int* lR, int* lP,
                      std::vector<uint8_t>* salt, std::vector<uint8_t>* gkHandle) {
    std::vector<uint8_t> raw;
    if (!readFile(std::string(kSpblobDir) + handleHex + ".pwd", &raw) || raw.size() < 20)
        return false;
    auto u32 = [&](size_t off) -> uint32_t {
        uint32_t v;
        memcpy(&v, raw.data() + off, 4);
        return be32toh(v);
    };
    *credType = static_cast<int32_t>(u32(4));
    *lN = raw[8];
    *lR = raw[9];
    *lP = raw[10];
    uint32_t saltLen = u32(12);
    if (16 + saltLen + 4 > raw.size()) return false;
    salt->assign(raw.begin() + 16, raw.begin() + 16 + saltLen);
    uint32_t gkLen = u32(16 + saltLen);
    if (20 + saltLen + gkLen > raw.size()) return false;
    gkHandle->assign(raw.begin() + 20 + saltLen, raw.begin() + 20 + saltLen + gkLen);
    return true;
}

bool gatekeeperVerify(const std::vector<uint8_t>& handle, const std::vector<uint8_t>& stretched,
                      HardwareAuthToken* hat) {
    std::string cmd =
            "/system/bin/gk_verify 0 " + hex(handle.data(), handle.size()) + " " +
            hex(stretched.data(), stretched.size());
    FILE* fp = popen(cmd.c_str(), "r");
    if (!fp) return false;
    char buf[512];
    std::string out;
    while (fgets(buf, sizeof(buf), fp)) out += buf;
    int rc = pclose(fp);
    if (!WIFEXITED(rc) || WEXITSTATUS(rc) != 0) {
        LINE("  gk_verify failed (rc=%d)", WIFEXITED(rc) ? WEXITSTATUS(rc) : -1);
        return false;
    }
    while (!out.empty() && (out.back() == '\n' || out.back() == '\r')) out.pop_back();
    std::vector<uint8_t> raw;
    if (!unhex(out, &raw) || raw.size() < 69) {
        LINE("  bad auth token (%zuB)", raw.size());
        return false;
    }
    auto u64 = [&](size_t off) -> uint64_t {
        uint64_t v;
        memcpy(&v, raw.data() + off, 8);
        return be64toh(v);
    };
    auto u32 = [&](size_t off) -> uint32_t {
        uint32_t v;
        memcpy(&v, raw.data() + off, 4);
        return be32toh(v);
    };
    hat->challenge = static_cast<int64_t>(u64(1));
    hat->userId = static_cast<int64_t>(u64(9));
    hat->authenticatorId = static_cast<int64_t>(u64(17));
    hat->authenticatorType = static_cast<HardwareAuthenticatorType>(u32(25));
    hat->timestamp.milliSeconds = static_cast<int64_t>(be64toh(*reinterpret_cast<const uint64_t*>(raw.data() + 29)));
    hat->mac.assign(raw.begin() + 37, raw.begin() + 69);
    return true;
}

int cmdCe(KeyMint& km, const std::string& credential) {
    LINE("===== ce =====");
    std::string handle;
    if (!getProtectorHandle(&handle)) {
        LINE("no sp-handle for user 0 in locksettings.db");
        return FAIL;
    }
    LINE("protector %s", handle.c_str());

    int32_t credType = CRED_NONE;
    int lN = 0, lR = 0, lP = 0;
    std::vector<uint8_t> salt, gkHandle, stretched;
    if (!readPasswordData(handle, &credType, &lN, &lR, &lP, &salt, &gkHandle) ||
        lN < 1 || lN > 20 || lR < 1 || lP < 1) {
        LINE("pwd record missing or malformed");
        return FAIL;
    }
    if (credType != CRED_NONE) {
        if (credential.empty()) return NEED_CREDENTIAL;
        stretched.resize(32);
        if (EVP_PBE_scrypt(credential.data(), credential.size(), salt.data(), salt.size(),
                           1ULL << lN, lR, lP, 64ULL << 20, stretched.data(),
                           stretched.size()) != 1) {
            LINE("scrypt failed");
            return FAIL;
        }
    }

    std::optional<HardwareAuthToken> authToken;
    if (credType != CRED_NONE) {
        HardwareAuthToken hat;
        if (gkHandle.empty() || !gatekeeperVerify(gkHandle, stretched, &hat)) return BAD_CREDENTIAL;
        authToken = hat;
    }

    std::vector<uint8_t> keyBlob, spblob, secdis;
    if (!getProtectorKeyBlob(handle, &keyBlob)) {
        LINE("synthetic_password_%s not in persistent.sqlite", handle.c_str());
        return FAIL;
    }
    if (!readFile(std::string(kSpblobDir) + handle + ".spblob", &spblob) || spblob.size() < 3 ||
        !readFile(std::string(kSpblobDir) + handle + ".secdis", &secdis)) {
        LINE("protector files for %s missing", handle.c_str());
        return FAIL;
    }
    LINE("spblob v%d type %d", spblob[0], spblob[1]);

    std::vector<uint8_t> protectorSecret = stretched;
    std::vector<uint8_t> sdh = personalizedHash("secdiscardable-transform", secdis);
    protectorSecret.insert(protectorSecret.end(), sdh.begin(), sdh.end());

    std::vector<uint8_t> intermediate, sp;
    Exit e = km.gcmDecrypt(keyBlob, {}, std::vector<uint8_t>(spblob.begin() + 2, spblob.end()),
                           authToken, &intermediate);
    if (e != OK) return e;
    std::vector<uint8_t> innerKey = personalizedHash("application-id", protectorSecret);
    innerKey.resize(32);
    if (!swGcmDecrypt(innerKey, intermediate, &sp)) {
        LINE("inner protector layer failed");
        return BAD_CREDENTIAL;
    }

    std::vector<uint8_t> secret =
            sp800Derive(sp, "fbe-key", "android-synthetic-password-personalization-context");
    std::vector<uint8_t> ceKey;
    e = retrieveKey(km, kUser0CeKeyDir, secret, &ceKey);
    std::fill(secret.begin(), secret.end(), 0);
    if (e != OK) return e;
    bool ok = addFscryptKey(km, ceKey, "user 0 CE", "CE0");
    std::fill(ceKey.begin(), ceKey.end(), 0);
    return ok ? OK : FAIL;
}

}  // namespace

int main(int argc, char** argv) {
    std::string cmd = argc > 1 ? argv[1] : "";
    if (cmd != "metadata" && cmd != "de" && cmd != "ce") {
        fprintf(stderr, "usage: %s metadata <userdata blkdev> | de | ce [credential]\n", argv[0]);
        return FAIL;
    }
    if (cmd == "metadata" && argc < 3) return FAIL;

    KeyMint km;
    if (!km.connect()) {
        LINE("IKeyMintDevice/default not found");
        return FAIL;
    }
    if (cmd == "metadata") return cmdMetadata(km, argv[2]);
    if (cmd == "de") return cmdDe(km);
    return cmdCe(km, argc > 2 ? argv[2] : "");
}
