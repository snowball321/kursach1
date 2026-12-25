#include "auth.hpp"

#include "binary_file.hpp"

#include <QList>
#include <QString>

#include <algorithm>
#include <array>
#include <fstream>
#include <map>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include <openssl/crypto.h>
#include <openssl/evp.h>
#include <openssl/rand.h>

namespace {
constexpr std::string_view legacySignature = "ACC1";
constexpr std::string_view signature = "ACC2";
constexpr int iterations = 600000;
constexpr int maxLoginLength = 40;
using Salt = std::array<unsigned char, 16>;
using Hash = std::array<unsigned char, 32>;

struct Account {
    Salt salt{};
    Hash hash{};
};

using Accounts = std::map<std::string, Account>;

bool validLogin(const std::string& login) {
    return !login.empty() && login.size() <= maxLoginLength
        && std::all_of(login.begin(), login.end(), [](char c) {
            return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')
                || (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '.';
        });
}

// Логины в локальном режиме содержат только символы ASCII.
std::string loginKey(std::string login) {
    for (char& c : login) {
        if (c >= 'A' && c <= 'Z') {
            c = static_cast<char>(c - 'A' + 'a');
        }
    }
    return login;
}

bool validNewPassword(const std::string& password) {
    const auto length = QString::fromStdString(password).toUcs4().size();
    return length >= 8 && length <= 128;
}

Hash hashPassword(const std::string& password, const Salt& salt) {
    Hash hash{};
    if (PKCS5_PBKDF2_HMAC(password.data(), static_cast<int>(password.size()),
                          salt.data(), static_cast<int>(salt.size()), iterations,
                          EVP_sha256(), static_cast<int>(hash.size()), hash.data()) != 1) {
        throw std::runtime_error("Не удалось вычислить хеш пароля.");
    }
    return hash;
}

void saveAccounts(const std::filesystem::path& file, const Accounts& accounts) {
    replaceBinaryFile(file, [&](std::ostream& output) {
        output.write(signature.data(), signature.size());
        for (const auto& [login, account] : accounts) {
            output.put(static_cast<char>(login.size()));
            output.write(login.data(), static_cast<std::streamsize>(login.size()));
            output.write(reinterpret_cast<const char*>(account.salt.data()), account.salt.size());
            output.write(reinterpret_cast<const char*>(account.hash.data()), account.hash.size());
        }
    });
}

void readAccount(std::istream& input, int loginSize, Accounts& accounts) {
    if (loginSize < 1 || loginSize > maxLoginLength) {
        throw std::runtime_error("Некорректный формат account.bin.");
    }
    std::string login(static_cast<std::size_t>(loginSize), '\0');
    Account account;
    if (!input.read(login.data(), loginSize)
        || !input.read(reinterpret_cast<char*>(account.salt.data()), account.salt.size())
        || !input.read(reinterpret_cast<char*>(account.hash.data()), account.hash.size())
        || !validLogin(login)) {
        throw std::runtime_error("Некорректный формат account.bin.");
    }
    if (!accounts.emplace(std::move(login), account).second) {
        throw std::runtime_error("В account.bin обнаружен повторяющийся логин.");
    }
}

Accounts loadAccounts(const std::filesystem::path& file) {
    Accounts accounts;
    if (!fileExists(file)) {
        return accounts;
    }

    std::ifstream input(file, std::ios::binary);
    std::array<char, signature.size()> marker{};
    if (!input.read(marker.data(), marker.size())) {
        throw std::runtime_error("Не удалось прочитать учётные данные из account.bin.");
    }
    const std::string_view version(marker.data(), marker.size());
    const auto eof = std::char_traits<char>::eof();
    if (version == legacySignature) {
        // ACC1 содержит одну запись. Хеш и соль переносятся в ACC2 при новой регистрации.
        readAccount(input, input.get(), accounts);
        if (input.peek() != eof) {
            throw std::runtime_error("Некорректный формат account.bin.");
        }
    } else if (version == signature) {
        for (int size = input.get(); size != eof; size = input.get()) {
            readAccount(input, size, accounts);
        }
    } else {
        throw std::runtime_error("Некорректный формат account.bin.");
    }
    if (input.bad() || !input.eof() || accounts.empty()) {
        throw std::runtime_error("Не удалось прочитать учётные данные из account.bin.");
    }
    return accounts;
}
} // namespace

void createAccount(const std::filesystem::path& file, const std::string& login,
                   const std::string& password) {
    if (!validLogin(login)) {
        throw std::invalid_argument("Логин: от 1 до 40 латинских букв, цифр или символов ._-.");
    }
    if (!validNewPassword(password)) {
        throw std::invalid_argument("Пароль должен содержать от 8 до 128 символов.");
    }

    auto accounts = loadAccounts(file);
    const auto key = loginKey(login);
    if (std::any_of(accounts.begin(), accounts.end(), [&key](const auto& entry) {
            return loginKey(entry.first) == key;
        })) {
        throw std::invalid_argument("Этот логин уже занят.");
    }

    Account account;
    if (RAND_bytes(account.salt.data(), static_cast<int>(account.salt.size())) != 1) {
        throw std::runtime_error("Не удалось получить случайную соль.");
    }
    account.hash = hashPassword(password, account.salt);
    accounts.emplace(login, account);
    saveAccounts(file, accounts);
}

bool authenticate(const std::filesystem::path& file, const std::string& login,
                  const std::string& password) {
    // Раньше минимум проверялся в байтах. Сохраняем вход для старых паролей.
    if (!validLogin(login) || password.size() < 8 || password.size() > 128 * 4) {
        return false;
    }
    const auto accounts = loadAccounts(file);
    const auto match = accounts.find(login);
    if (match == accounts.end()) {
        return false;
    }
    const auto& account = match->second;
    const auto hash = hashPassword(password, account.salt);
    return CRYPTO_memcmp(hash.data(), account.hash.data(), hash.size()) == 0;
}

std::filesystem::path profileDirectory(const std::filesystem::path& root, const std::string& login) {
    if (!validLogin(login)) throw std::invalid_argument("Некорректный логин.");
    // Шестнадцатеричное имя каталога различает регистр даже на Windows.
    std::string key = "user-";
    constexpr char hex[] = "0123456789abcdef";
    for (unsigned char c : login) {
        key += hex[c >> 4];
        key += hex[c & 15];
    }
    const auto directory = root / key;
    if (std::filesystem::is_symlink(directory)) {
        throw std::runtime_error("Каталог журнала не может быть символической ссылкой.");
    }
    std::filesystem::create_directories(directory);
    return directory;
}
