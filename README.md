# 🔐 Secure File Vault: Arduino + C++ + x86 Assembly

A secure file vault built from **three layers working together**: Arduino hardware, a C++ controller program, and **32-bit MASM assembly code** that performs the core security operations (PIN verification, encryption, decryption and checksum).

> COAL (Computer Organization and Assembly Language) Final Project
> FAST-NUCES Islamabad, BS Cybersecurity, Fall 2026

## 🧩 Project Overview
The user types a PIN on a physical keypad connected to an Arduino Uno. The Arduino sends the input to a laptop over USB serial, where a C++ program passes it to **assembly procedures** for verification. The secret text is encrypted by assembly code and stored on a microSD card, along with a checksum to detect tampering.

| Layer | Technology | Role |
|---|---|---|
| **Hardware** | Arduino Uno, keypad, I2C LCD, LEDs, buzzer, microSD | Input, output and storage |
| **Controller software** | C++ (Visual Studio, x86) | Menus, PIN logic, serial communication via Windows API |
| **Security core** | **32-bit MASM assembly** | PIN check, encryption, decryption, checksum |

## ⚙️ Assembly Code (VaultAsm.asm)
All procedures follow the **32-bit cdecl calling convention**: arguments are read from the stack, the result is returned in `EAX`, and `ESI`/`EDI` are saved and restored. They are called directly from the C++ program.

| Procedure | What it does |
|---|---|
| `VerifyPin` | Compares the typed PIN with the correct PIN character by character; returns 1 (match) or 0 |
| `EncryptBuffer` | ROT47 encryption: shifts printable ASCII (33 to 126) forward by 47, wrapping around |
| `DecryptBuffer` | Reverses the encryption (47 + 47 = 94, the size of the range) |
| `ComputeChecksum` | Computes `result = result * 31 + char` over the encrypted text and returns it mod 10000 as a 4-digit value |

## ✨ Features
- PIN-protected access using a 4x4 matrix keypad
- Separate **Main PIN** and **Owner PIN**
- **Lockout** after 3 wrong attempts
- **Assembly-level ROT47 encryption** of stored data (up to 56 characters)
- **Checksum integrity check**: if the file on the SD card is modified, decryption is refused and the LCD shows a warning
- Live feedback through LCD, green/red LEDs and buzzer
- Arduino and laptop communicate over serial at 9600 baud

## 📋 Menus
**Main menu:** 1. Show encrypted data, 2. Owner mode, 3. Exit
**Owner mode:** 1. Show decrypted data, 2. Enter new data, 3. Remove data, 4. Exit owner mode

## 📁 Project Files
| File | Runs on | Purpose |
|---|---|---|
| `SecureFileVault.ino` | Arduino Uno | Keypad, LCD, LEDs, buzzer, microSD handling |
| `VaultApp.cpp` | Laptop | Main program, menus, PIN logic, serial communication |
| `VaultAsm.asm` | Laptop (linked with C++) | PIN check, encryption, decryption, checksum |

## 🧰 Requirements
**Hardware**
- Arduino Uno
- 4x4 matrix keypad (pins 2 to 9)
- 16x2 I2C LCD (address `0x27`, SDA A4, SCL A5)
- microSD card module (CS pin 10, SPI)
- Green LED, red LED, buzzer (pins A0, A1, A2)
- USB cable

**Software**
- Arduino IDE 2.3.11 with libraries `Keypad`, `LiquidCrystal I2C`, `SD`, `SPI`, `Wire`
- Visual Studio (C++ console app, **x86** platform) with **MASM** enabled

## 🚀 Getting Started
1. Wire the circuit as listed above.
2. Upload `SecureFileVault.ino` to the Arduino Uno using Arduino IDE.
3. Create a Visual Studio C++ console project (x86), add `VaultApp.cpp` and `VaultAsm.asm`, and enable MASM in *Build Customizations*.
4. Build and run with your COM port as an argument:
   ```
   VaultApp.exe COM8
   ```
5. Enter the PIN on the keypad and use the console menu.

## ⚠️ Limitations
This is a **learning project**. ROT47 and the checksum have no strong secret key, so it is **not suitable for protecting real sensitive data**. PINs are fixed inside the program.

## 🔮 Future Improvements
- Audit log on the SD card
- Delay after failed attempts
- Automatic lock after inactivity
- Keyed cipher (e.g. AES)
- Support for multiple entries

## 👥 Team
| Name | Contribution |
|---|---|
| Muhammad Ahmed Waseem | Software (C++ and assembly), hardware help |
| Hassan Liaqat | Software (C++ and assembly), hardware help |
| Ezaan Athar | Software (C++ and assembly), hardware help |
| Muhammad Taha Sohail | Hardware design, wiring and assembly |
| Aown Ansar | Hardware design, wiring and assembly |
| Huzaifa Anwar | Hardware design, wiring and assembly |

**Instructor:** Maheen Arshad, FAST-NUCES Islamabad

## 📸 Demo
*Add photos of the circuit, a screenshot of the console app, and a demo video/GIF here.*
