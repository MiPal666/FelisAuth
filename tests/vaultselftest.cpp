#include "vaultselftest.h"
#include "../security/vaultcrypto.h"
#include "../security/pincrypto.h"
#include <algorithm>
#include <cstdio>
#include <string>

// No real database, Qt application, files, or credentials are accessed.
int vaultSelfTest() {
    int failures = 0;
    auto check = [&failures](const char *name, bool ok) {
        std::printf("%s: %s\n", name, ok ? "OK" : "FAIL");
        if (!ok) ++failures;
    };
    FaVault::Key key{}, wrong{};
    if (!FaVault::newKey(key) || !FaVault::newKey(wrong)) {
        FaVault::wipe(key); FaVault::wipe(wrong);
        std::puts("Random key generation: FAIL"); return 1;
    }
    check("Random keys differ", key != wrong);
    const std::string fixture = "[{\"issuer\":\"Synthetic test\",\"secret\":\"JBSWY3DPEHPK3PXP\"}]";
    FaVault::Bytes plain(fixture.begin(), fixture.end()), enc, enc2, opened;
    const bool sealed = FaVault::seal(key, plain, enc);
    check("Vault encrypt", sealed);
    check("Vault round trip", sealed && FaVault::open(key, enc, opened) && opened == plain);
    check("Fresh nonce", sealed && FaVault::seal(key, plain, enc2) && enc != enc2);
    check("Wrong vault key rejected", sealed && !FaVault::open(wrong, enc, opened) && opened.empty());
    if (sealed) {
        for (const auto offset : {std::size_t(0), std::size_t(8), enc.size()-1}) {
            auto altered = enc; altered[offset] ^= 1;
            check(offset == 0 ? "Magic tamper rejected" : offset == 8 ? "Nonce tamper rejected" : "Tag tamper rejected",
                  !FaVault::open(key, altered, opened) && opened.empty());
        }
        auto truncated = enc; truncated.pop_back();
        check("Truncated vault rejected", !FaVault::open(key, truncated, opened) && opened.empty());
    }
    check("Empty vault envelope rejected", !FaVault::open(key, {}, opened) && opened.empty());
    FnpPin::Pepper pepper{};
    FnpPin::Bytes raw(key.begin(), key.end()), wrapped, restored;
    const bool wrappedOk = FnpPin::newPepper(pepper) && FnpPin::seal("123456", pepper, raw, wrapped);
    check("PIN wraps vault key", wrappedOk);
    check("Wrong PIN rejected", wrappedOk && !FnpPin::open("654321", pepper, wrapped, restored));
    check("Correct PIN restores key", wrappedOk && FnpPin::open("123456", pepper, wrapped, restored) && restored == raw);
    if (wrappedOk && restored.size() == key.size() && restored == raw) {
        FaVault::Key recovered{};
        std::copy(restored.begin(), restored.end(), recovered.begin());
        check("Recovered key opens vault", sealed && FaVault::open(recovered, enc, opened) && opened == plain);
        FaVault::wipe(recovered);
    } else check("Recovered key opens vault", false);
    if (wrappedOk && !wrapped.empty()) {
        auto altered = wrapped; altered.back() ^= 1;
        check("Wrapped key tamper rejected", !FnpPin::open("123456", pepper, altered, restored));
        FnpPin::wipe(altered);
    }
    check("PIN length bounds", !FnpPin::validPin("12345") && FnpPin::validPin("123456") &&
          FnpPin::validPin("012345678901") && !FnpPin::validPin("0123456789012") &&
          !FnpPin::validPin("12345a"));
    FnpPin::Bytes longWrapped;
    const bool longOk = FnpPin::seal("012345678901", pepper, raw, longWrapped);
    check("12-digit PIN round trip", longOk && FnpPin::open("012345678901", pepper, longWrapped, restored) && restored == raw);
    check("Truncated long PIN rejected", longOk && !FnpPin::open("012345", pepper, longWrapped, restored) && restored.empty());
    FnpPin::wipe(longWrapped);
    FaVault::wipe(key); FaVault::wipe(wrong); FaVault::wipe(plain); FaVault::wipe(opened);
    FnpPin::wipe(raw); FnpPin::wipe(wrapped); FnpPin::wipe(restored); FnpPin::wipe(pepper);
    std::printf("Crypto self-test: %s\n", failures ? "FAIL" : "OK");
    return failures ? 1 : 0;
}
