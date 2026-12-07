// Secure File Vault - laptop program (Windows, x86)
// Build together with VaultAsm.asm.  Run:  VaultApp.exe COM8
//
// The Arduino keypad is used for the PIN and the menus.
// This program checks the PIN (assembly VerifyPin), counts wrong attempts,
// encrypts/decrypts the data (assembly) and prints the menus.

#include <windows.h>     // only needed for the serial port
#include <iostream>
#include <string>
#include <cstdlib>
using namespace std;

extern "C" int  __cdecl VerifyPin(const char* entered, const char* correct);
extern "C" void __cdecl EncryptBuffer(char* text, unsigned int length);
extern "C" void __cdecl DecryptBuffer(char* text, unsigned int length);
extern "C" unsigned int __cdecl ComputeChecksum(const char* text, unsigned int length);

const string MAIN_PIN = "1234";
const string OWNER_PIN = "5678";
const int MAX_TEXT = 60;
const int CHECK_DIGITS = 4;                // checksum is saved as 4 digits after the encrypted text
const int MAX_INPUT = MAX_TEXT - CHECK_DIGITS;

// ---------------- serial port (the only Windows-specific part) ----------------

HANDLE openPort(const string& portName) {
    string path = "\\\\.\\" + portName;
    HANDLE port = CreateFileA(path.c_str(), GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
    if (port == INVALID_HANDLE_VALUE) return port;

    DCB settings = {};
    settings.DCBlength = sizeof(settings);
    GetCommState(port, &settings);
    settings.BaudRate = CBR_9600;
    settings.ByteSize = 8;
    settings.StopBits = ONESTOPBIT;
    settings.Parity = NOPARITY;
    settings.fDtrControl = DTR_CONTROL_ENABLE;   // opening the port resets the Arduino
    SetCommState(port, &settings);

    COMMTIMEOUTS timeouts = {};
    timeouts.ReadTotalTimeoutConstant = 1000;    // a read waits at most 1 second
    SetCommTimeouts(port, &timeouts);

    PurgeComm(port, PURGE_RXCLEAR);              // throw away old bytes
    return port;
}

void sendLine(HANDLE port, const string& text) {
    string message = text + "\n";
    DWORD written = 0;
    WriteFile(port, message.c_str(), (DWORD)message.size(), &written, NULL);
}

// Reads one line from the Arduino. Returns "" if nothing arrived within 1 second.
string readLine(HANDLE port) {
    string line = "";
    while (true) {
        char c;
        DWORD got = 0;
        ReadFile(port, &c, 1, &got, NULL);
        if (got == 0) {
            if (line.empty()) return "";     // nothing received
            continue;                        // half a line received: wait for the rest
        }
        if (c == '\n') return line;
        if (c != '\r') line += c;
    }
}

// ---------------- helpers ----------------

// If the Arduino restarts in the middle of a session, stop the program.
void stopIfRestarted(const string& line, HANDLE port) {
    if (line.find("BOOT") != string::npos) {
        cout << "\nThe Arduino restarted. Run the program again.\n";
        CloseHandle(port);
        exit(1);
    }
}

// Waits for the Arduino and the microSD card.
void waitForCard(HANDLE port) {
    cout << "Waiting for the Arduino and the microSD card...\n";
    int silent = 0;
    while (true) {
        string line = readLine(port);
        if (line.find("CARD_READY") != string::npos) {
            cout << "microSD card ready.\n";
            return;
        }
        if (line.find("SD_ERROR") != string::npos) {
            cout << "SD card not found. Insert it and check the wiring.\n";
        }
        if (line == "") {
            silent++;
            if (silent % 6 == 0) {
                cout << "No reply. Check the COM port, close the Serial Monitor,\n";
                cout << "and press the reset button on the Arduino.\n";
                sendLine(port, "STATUS");
            }
        }
    }
}

// Waits until the Arduino sends the typed PIN ("PIN:1234") and returns the digits.
string waitForPin(HANDLE port) {
    while (true) {
        string line = readLine(port);
        stopIfRestarted(line, port);
        size_t pos = line.find("PIN:");
        if (pos != string::npos) {
            return line.substr(pos + 4);
        }
    }
}

// Shows a menu on the Arduino and waits for the key pressed on the keypad.
string waitForKey(HANDLE port, const string& menuCommand) {
    sendLine(port, menuCommand);
    while (true) {
        string line = readLine(port);
        stopIfRestarted(line, port);
        size_t pos = line.find("KEY:");
        if (pos != string::npos && line.size() > pos + 4) {
            return line.substr(pos + 4, 1);
        }
    }
}

// Waits (about 10 seconds) for one of two replies. True if the "good" one came.
bool waitForReply(HANDLE port, const string& good, const string& bad) {
    for (int i = 0; i < 10; i++) {
        string line = readLine(port);
        if (line.find(good) != string::npos) return true;
        if (line.find(bad) != string::npos) return false;
    }
    return false;
}

// Asks the Arduino for the stored data. False if the Arduino did not answer.
bool readData(HANDLE port, string& data) {
    sendLine(port, "READ");
    data = "";
    bool gotData = false;
    for (int i = 0; i < 10; i++) {
        string line = readLine(port);
        size_t pos = line.find("DATA:");
        if (pos != string::npos) {
            data = line.substr(pos + 5);
            gotData = true;
        }
        if (line.find("DATA_END") != string::npos) return gotData;
    }
    return false;
}

// ---------------- integrity check ----------------

// Checksum of the encrypted text (assembly), written as exactly 4 digits.
string makeChecksum(const string& encrypted) {
    unsigned int value = ComputeChecksum(encrypted.c_str(), (unsigned int)encrypted.size());
    string digits = to_string(value);
    while ((int)digits.size() < CHECK_DIGITS) {
        digits = "0" + digits;
    }
    return digits;
}

// The stored text is "encrypted text + 4 digits". Splits it and recalculates the checksum.
// True if the saved checksum is the same as the new one (data unchanged).
bool checkIntegrity(const string& stored, string& encrypted) {
    encrypted = "";
    if ((int)stored.size() <= CHECK_DIGITS) return false;
    encrypted = stored.substr(0, stored.size() - CHECK_DIGITS);
    string saved = stored.substr(stored.size() - CHECK_DIGITS);
    return saved == makeChecksum(encrypted);
}

// ---------------- PIN check ----------------

// Asks for a PIN on the Arduino keypad. Allows 3 tries. True if the PIN was right.
bool login(HANDLE port, bool owner) {
    string correct = MAIN_PIN;
    if (owner) correct = OWNER_PIN;

    if (owner) sendLine(port, "OWNER_PROMPT");
    else sendLine(port, "ENTER_MAIN_PIN");
    cout << "Type the 4-digit PIN on the Arduino keypad, then press #.\n";

    int wrong = 0;
    while (wrong < 3) {
        string entered = waitForPin(port);

        // the check is done by the assembly procedure
        if (VerifyPin(entered.c_str(), correct.c_str()) == 1) {
            if (owner) sendLine(port, "OWNER_OK");
            else sendLine(port, "MAIN_OK");
            cout << "PIN correct.\n";
            return true;
        }

        wrong++;
        cout << "Wrong PIN (" << wrong << " of 3).\n";
        if (wrong == 3) {
            if (owner) sendLine(port, "OWNER_LOCKED");
            else sendLine(port, "MAIN_LOCKED");
        } else {
            if (owner) sendLine(port, "OWNER_BAD");
            else sendLine(port, "MAIN_BAD");
        }
    }
    return false;
}

// ---------------- vault actions ----------------

void showEncrypted(HANDLE port) {
    string data;
    if (!readData(port, data)) {
        cout << "Could not read the SD card.\n";
        return;
    }
    cout << "\nEncrypted data on the SD card:\n";
    if (data == "[NO DATA]") {
        cout << "(nothing stored)\n";
        return;
    }
    string encrypted;
    bool intact = checkIntegrity(data, encrypted);
    cout << data << "\n";
    if (intact) {
        cout << "Integrity check: OK (data is unchanged).\n";
    } else {
        cout << "WARNING: Integrity check FAILED. The data was modified or damaged.\n";
    }
}

void showDecrypted(HANDLE port) {
    string data;
    if (!readData(port, data)) {
        cout << "Could not read the SD card.\n";
        return;
    }
    if (data == "[NO DATA]") {
        cout << "Nothing stored.\n";
        sendLine(port, "DISPLAY:No data");
        return;
    }

    string encrypted;
    if (!checkIntegrity(data, encrypted)) {
        cout << "\nWARNING: Integrity check FAILED. The data was modified or damaged.\n";
        cout << "Decryption cancelled.\n";
        sendLine(port, "DISPLAY:DATA MODIFIED");
        return;
    }
    DecryptBuffer(&encrypted[0], (unsigned int)encrypted.size());   // assembly: ROT47
    cout << "\nIntegrity check: OK (data is unchanged).\n";
    cout << "Decrypted data:\n" << encrypted << "\n";
    sendLine(port, "DISPLAY:" + encrypted);
}

void enterData(HANDLE port) {
    string text = "";
    while (text.empty()) {
        cout << "Type the new data (max " << MAX_INPUT << " characters), then press Enter: ";
        getline(cin, text);
    }
    if ((int)text.size() > MAX_INPUT) {
        text = text.substr(0, MAX_INPUT);
        cout << "Text was cut to " << MAX_INPUT << " characters.\n";
    }

    string secret = text;
    EncryptBuffer(&secret[0], (unsigned int)secret.size());         // assembly: ROT47
    string checksum = makeChecksum(secret);                         // assembly: checksum of encrypted text
    sendLine(port, "STORE:" + secret + checksum);

    if (waitForReply(port, "STORED", "STORE_ERROR")) {
        cout << "You typed:  " << text << "\n";
        cout << "Encrypted:  " << secret << "\n";
        cout << "Checksum:   " << checksum << "\n";
        cout << "Saved on the SD card (old data was replaced).\n";
    } else {
        cout << "Saving failed. Check the SD card.\n";
    }
}

void removeData(HANDLE port) {
    sendLine(port, "DELETE");
    if (waitForReply(port, "DELETED", "DELETE_ERROR")) cout << "Data removed from the SD card.\n";
    else cout << "Delete failed.\n";
}

// ---------------- menus ----------------

// Returns false if the owner PIN was wrong 3 times.
bool ownerMode(HANDLE port) {
    if (!login(port, true)) return false;

    while (true) {
        cout << "\n--- OWNER MODE ---\n";
        cout << "1. Show decrypted data\n";
        cout << "2. Enter new data\n";
        cout << "3. Remove data\n";
        cout << "4. Exit owner mode\n";
        cout << "Press an option on the Arduino keypad: ";

        string choice = waitForKey(port, "MENU_ON:O");
        cout << choice << "\n";

        if (choice == "1") showDecrypted(port);
        else if (choice == "2") enterData(port);
        else if (choice == "3") removeData(port);
        else if (choice == "4") return true;
        else cout << "Invalid option.\n";
    }
}

void mainMenu(HANDLE port) {
    while (true) {
        cout << "\n--- SECURE FILE VAULT ---\n";
        cout << "1. Show encrypted data\n";
        cout << "2. Owner mode\n";
        cout << "3. Exit\n";
        cout << "Press an option on the Arduino keypad: ";

        string choice = waitForKey(port, "MENU_ON:M");
        cout << choice << "\n";

        if (choice == "1") {
            showEncrypted(port);
        } else if (choice == "2") {
            if (!ownerMode(port)) {
                cout << "Owner PIN failed 3 times. System blocked.\n";
                return;
            }
        } else if (choice == "3") {
            sendLine(port, "GOODBYE");
            cout << "Goodbye.\n";
            return;
        } else {
            cout << "Invalid option.\n";
        }
    }
}

int main(int argc, char* argv[]) {
    if (argc != 2) {
        cout << "Usage: VaultApp.exe COM8\n";
        return 1;
    }

    HANDLE port = openPort(argv[1]);
    if (port == INVALID_HANDLE_VALUE) {
        cout << "Cannot open " << argv[1] << ". Close the Serial Monitor and check the port number.\n";
        return 1;
    }

    waitForCard(port);

    if (login(port, false)) {
        mainMenu(port);
    } else {
        cout << "Main PIN failed 3 times. System blocked.\n";
    }

    cout << "To use the vault again, press RESET on the Arduino and run this program again.\n";
    CloseHandle(port);
    return 0;
}
