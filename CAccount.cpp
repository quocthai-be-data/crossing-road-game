#include "CAccount.h"
#include <algorithm>
#include <cctype>
#include <limits>
#include <sstream>
using namespace std;

namespace {
bool parsePlayCount(const string& text, int& value) {
    if (text.empty() || text.size() > 10) return false;
    size_t i = 0;
    while (i < text.size() && isspace(static_cast<unsigned char>(text[i]))) ++i;
    if (i >= text.size()) return false;

    long long parsed = 0;
    bool anyDigit = false;
    for (; i < text.size(); ++i) {
        const unsigned char ch = static_cast<unsigned char>(text[i]);
        if (isspace(ch)) break;
        if (!isdigit(ch)) return false;
        anyDigit = true;
        parsed = parsed * 10 + (ch - '0');
        if (parsed > (numeric_limits<int>::max)()) return false;
    }
    for (; i < text.size(); ++i) {
        if (!isspace(static_cast<unsigned char>(text[i]))) return false;
    }
    if (!anyDigit) return false;
    value = static_cast<int>(parsed);
    return true;
}

bool isUsablePlayerName(const string& name) {
    if (name.empty() || name.size() > 20 || name.find('|') != string::npos) return false;
    return all_of(name.begin(), name.end(), [](unsigned char ch) {
        return ch >= 32 && ch <= 126;
    });
}
}

CAccount::CAccount() : mPlayCount(0) {}
CAccount::CAccount(const string& name, int playCount) : mName(name), mPlayCount(playCount) {}

string CAccount::getName()      const { return mName; }
int    CAccount::getPlayCount() const { return mPlayCount; }
void   CAccount::incrementPlayCount()  { mPlayCount++; }

vector<CAccount> CAccount::loadAll(const string& path) {
    vector<CAccount> accounts;
    ifstream f(path);
    if (!f.is_open()) return accounts;
    string line;
    while (getline(f, line)) {
        if (line.empty()) continue;

        string name;
        string countText;
        const size_t pos = line.rfind('|');
        if (pos != string::npos) {
            name = line.substr(0, pos);
            countText = line.substr(pos + 1);
        } else {
            istringstream iss(line);
            if (!(iss >> name >> countText)) continue;
        }

        int count = 0;
        if (!isUsablePlayerName(name) || !parsePlayCount(countText, count)) continue;
        accounts.emplace_back(name, count);
    }
    f.close();
    return accounts;
}

void CAccount::saveAll(const vector<CAccount>& accounts, const string& path) {
    ofstream f(path);
    if (!f.is_open()) return;
    for (const auto& acc : accounts) {
        f << acc.getName() << '|' << acc.getPlayCount() << '\n';
    }
    f.close();
}

CAccount* CAccount::findByName(vector<CAccount>& accounts, const string& name) {
    for (auto& acc : accounts) {
        if (acc.getName() == name) return &acc;
    }
    return nullptr;
}

