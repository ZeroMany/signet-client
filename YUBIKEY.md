# Unlocking Signet with a YubiKey

You can set up Signet so that unlocking needs **both** your master password
**and** a touch of your YubiKey. Without the YubiKey, even the right password
won't open the vault. Everything happens on your computer. There's no
account, no server and no internet connection.

## How it works

The Signet never sees your master password. The app scrambles it into a
32-byte *login key*, and the Signet uses that key to decrypt the vault key
it keeps inside. The vault stays encrypted on the device the whole time.

With a YubiKey switched on, the app makes the login key from two things:

1. your password, scrambled with scrypt as before, and
2. your YubiKey's answer to a *challenge*. The YubiKey only answers after
   you touch it.

The challenge is built from a random value (the *salt*) that the Signet
stores and, since 1.0 Beta 1, from your scrambled password too. So a wrong
password gives a different challenge, and the YubiKey's answer for one
password guess is no use for any other: someone who holds your YubiKey has
to touch it once for every guess. Signets set up with an earlier version
keep the older, salt-only challenge until the next password change or
challenge refresh, which moves them over by itself. Nothing extra is saved
on your computer, and any computer with
this app can unlock your Signet as long as you have the password and the
YubiKey. A new salt, and so a new challenge, is made each time you change
your password or your key, and each time you refresh the challenge (see
below).

The Signet also records that a YubiKey is required. This app then always
asks for the key. Older Signet apps don't recognise the setting, so they
refuse to unlock instead of quietly trying the password alone.

## What you need

### Supported keys

The YubiKey feature uses the **HMAC-SHA1 challenge-response** feature of the
YubiKey's "OTP" application. It reaches the key over USB through the key's
keyboard ("OTP") interface, which is the connection that can wait for your
touch. If that interface is switched off, the app falls back to the key's
smart-card interface (CCID). That one can't wait for a touch, so a slot with
*Require touch* won't work over it.

| Key | Works? |
|---|---|
| YubiKey 5 series (5 NFC, 5C, 5C NFC, 5 Nano, 5C Nano, 5Ci), including FIPS | Yes |
| YubiKey NEO | Yes |
| YubiKey 4 series | Not tested. It should work: it has the same OTP interface. |
| YubiKey "Security Key" series (blue) | **No**. It only does FIDO. |
| YubiKey Bio | **No**. It only does FIDO. |
| Other brands | Not supported. |

On a computer, use the key over **USB**. On an **Android phone**, hold it
against the phone (**NFC**, see below), so the Signet can stay in the
phone's only USB port.

The key's **OTP** interface must be on for USB. It is on by default. You can
check in YubiKey Manager under *Interfaces*.

### Computers

| System | What's needed |
|---|---|
| Windows 10 / 11 | Nothing extra. |
| macOS 15 or newer | The first time, macOS may ask to let Signet Vibe use *Input Monitoring*, because the YubiKey's OTP interface looks like a keyboard. Allow it in System Settings → Privacy & Security → Input Monitoring, then restart the app. The app only sends commands to the key. It doesn't read your typing. |
| Linux | Your user must be allowed to open the YubiKey. Many systems already allow it through Yubico's rules (package `libykpers-1-1` or `yubikey-personalization`). If not, copy `client/hwkey/linux/70-yubikey.rules` (also included with the Linux download) to `/etc/udev/rules.d/`, run `sudo udevadm control --reload`, then unplug and replug the key. The app also needs the `libpcsclite1` library, which most desktops already have. The `pcscd` service is only needed for the smart-card fallback. |

### Android phones

The Android app uses the YubiKey over **NFC**: the Signet stays plugged
into the phone, and you hold the YubiKey against the back of the phone
when the app asks. You need:

- a YubiKey with NFC: **YubiKey 5 NFC**, **5C NFC** or **NEO** (the Nano,
  5C and 5Ci have no NFC),
- NFC switched on in the phone's settings,
- the key's **OTP** application switched on for NFC (YubiKey Manager,
  *Interfaces*, *NFC*). It is on by default.

The slot must be set up on a computer first (below). After that, the phone
gets exactly the same answer from the key as a computer does, so the same
Signet unlocks on both.

If your phone has no NFC, or you prefer a cable, a YubiKey plugged in
over USB also works, as long as the Signet stays plugged in too (through a
USB hub). Android asks once whether Signet Vibe may use the YubiKey. Swapping
the Signet and the YubiKey in the one port doesn't work, because the app
needs the Signet while it talks to the key.

Over NFC the YubiKey never asks for a touch: holding it to the phone is
the touch. The app can't tell whether *Require touch* is on, so it only
checks that the answer wasn't instant (a key left lying on the phone).

## Setting up the YubiKey slot

A YubiKey has two slots. You need one of them set up for challenge-response,
with **Require touch** on. Slot 2 is usually free. Slot 1 often holds the
YubiKey's typing ("OTP") feature, and overwriting it removes that.

**With YubiKey Manager** (free from Yubico):

1. Open *Applications → OTP*.
2. Next to *Long Touch (Slot 2)*, click *Configure*, then choose
   *Challenge-response*.
3. Click *Generate* to make a random secret key.
4. **Write the secret down** (40 characters, 0-9 and a-f) and keep it
   somewhere safe, away from your Signet. This is your recovery secret.
5. Tick **Require touch** and click *Finish*.

**With the command line:**

    ykman otp chalresp --touch --generate 2

It prints the generated secret. Write it down.

**Making a backup YubiKey (recommended).** Set up a second YubiKey's slot
with the *same* secret. In YubiKey Manager, paste the secret instead of
clicking *Generate*. On the command line, run
`ykman otp chalresp --touch 2 <secret>`. Either key will then unlock your
Signet.

**Already use the slot for KeePassXC?** You can share it. Signet Vibe sends a
different challenge, so it gets a different answer.

## Turning it on

1. Unlock your Signet as usual.
2. Open **Device → YubiKey...**.
3. Type your master password and pick the slot.
4. Show the app how you'd recover if the key is lost:
   - type the slot's secret, **or**
   - choose *I have a backup YubiKey*. You'll be asked to swap keys
     partway through.
5. Click **Turn on** and touch the YubiKey each time it blinks. The app asks
   for **two** touches, about a second apart. The second one tells it how
   the slot reads challenges, so the recovery secret works later. Lift your
   finger after each touch and wait for the next blink.
6. Press and hold the Signet's button to confirm.

The app checks that the recovery secret, or the backup key, gives exactly
the same answer as your YubiKey. If it doesn't, nothing is changed.

**Then make a new backup** (Device → Backup to file). See the limits below.

## Unlocking

1. Type your master password and press **Unlock**.
2. Touch the YubiKey when it blinks. On a phone, hold the YubiKey flat
   against the back of the phone (near the NFC reader, often by the camera)
   until the message closes.
3. Press the Signet's button.

If something goes wrong, the app tells you what happened and sends nothing
to the Signet:

- **No YubiKey, or two plugged in:** plug in just one and try again.
- **Slot not set up:** set it up as described above.
- **Not touched in time:** the key waits about 15 seconds. Try again.
- **Cancel pressed:** nothing is sent.
- **The slot answered without a touch:** if an answer comes back instantly
  (for example because your finger was still on the key), the app asks you
  to lift your finger and asks the key once more. Only if the second answer
  is instant too does it stop. Then either touch only when the key blinks,
  or *Require touch* was turned off: turn it back on in YubiKey Manager,
  keeping the same secret.
- **Smart-card service missing:** see *Computers* above.
- **"Incorrect password, or not the right YubiKey or recovery secret":** the
  Signet can't tell which part was wrong.

## Changing the master password

**Device → Change master password** works as before. The YubiKey stays on,
and you touch it twice: once for the old password, once for the new one.
Your recovery secret and backup key keep working.

## Refreshing the challenge

The YubiKey always gives the same answer to the same challenge, so a
recorded answer works like a second password. Refreshing gives the Signet a
new random salt, and so a new challenge, and re-locks the vault under the
answer to it. An answer (or login key) recorded before the refresh can no
longer unlock this Signet.

Nothing else changes: same password, same YubiKey slot secret, so your backup
YubiKeys, the recovery secret and the app on your other computers and phone
keep working without any changes. The app asks the Signet for its salt every
time it connects, and doesn't save it.

- **Automatically.** In **Settings**, *Refresh the YubiKey challenge every*
  sets how often (default 30 days, or *Never*). When it's due, the app asks
  right after you unlock: touch your YubiKey once, then hold the Signet's
  button. *Later* asks again at the next unlock. The app saves only the
  date of the last refresh, per computer. It isn't asked for when you
  unlock with the recovery secret.
- **By hand.** **Settings → Refresh now...**, or **Device → YubiKey...** and
  *Refresh the challenge*. This one can also check that a backup YubiKey
  still matches, and stops without changing anything if it doesn't.

Backup files and backup Signets made before a refresh keep the old
challenge. They still open with your password and any of your YubiKeys. Make
a new backup (or refresh the backup Signet too) to move them on.

## Switching to a different YubiKey or slot

Open **Device → YubiKey...**, choose *Switch to a different YubiKey or slot*,
and confirm your current key with a touch, or with its recovery secret if
you've lost it. Then set up the new key the same way as when turning it on.
Afterwards the old key and its secret no longer work.

## Turning it off

Open **Device → YubiKey...**, choose *Turn the YubiKey off*, enter your
password, and touch the current key (or use its recovery secret). After you
confirm on the Signet, the password alone unlocks it again.

## If you lose or break your YubiKey

On the unlock screen, tick **I don't have my YubiKey: use my recovery secret
instead**, type the slot's secret, and unlock as usual. The app computes the
YubiKey's answer itself from the secret. Then open **Device → YubiKey...** to
switch to a new key or turn the requirement off.

If you have a backup YubiKey, just use it instead.

## Limits

- **Without the key, the secret and a backup key, the vault can't be
  opened.** There's no back door. That's why the app won't turn the key on
  until you've shown a way to recover.
- **Old backups stay password-only.** A backup file made *before* you turned
  the YubiKey on can still be opened with the password alone. Restoring it
  also puts the Signet back to password-only. Make a fresh backup after
  turning the key on, and keep or delete the old ones with that in mind.
- **The recovery secret is powerful.** The written-down secret plus your
  password can unlock the vault without any YubiKey. Store it as carefully
  as the key.
- **The challenge stays the same between refreshes.** Someone who sees one
  whole unlock (the challenge and the answer, for example malware on your
  computer) gets an answer that works until the next refresh. With the
  older, salt-only challenge, just borrowing your YubiKey for one touch was
  enough. If you think that happened, refresh now
  (**Settings → Refresh now...**). The Signet's button press is still needed
  for every refresh, so a program on your computer can't do it silently.
- **The touch check is a timing check.** The YubiKey can't report whether
  *Require touch* is on. Over the keyboard interface the key does report
  that it is blinking and waiting, and the app accepts that as proof.
  Otherwise it refuses answers that come back too quickly for a person to
  have touched the key (after asking once more, in case a finger was
  already on it).
- **On a phone, the touch check is weaker.** Over NFC the YubiKey answers
  as soon as it is held to the phone, whatever its *Require touch* setting.
- **Android has been tested without real hardware too.** The NFC and USB
  code on the phone is new; try it with a backed-up Signet first.
- **Tested without real hardware.** The automatic tests use a pretend
  YubiKey and a pretend Signet. Try it out with a backed-up Signet first.

## For developers

- Code: `client/hwkey/` (`loginkey.*` maths, `yubikeyhid*` keyboard-interface
  driver, `yubikey.*` driver choice and PC/SC fallback, `yubikeyapdu.*` and
  `yubikey_android.cpp` the Android NFC and USB driver, with its Java half in
  `client/android/package/src/com/nthdimtech/YubiKeyNfc.java` and
  `YubiKeyUsb.java`,
  `loginkeybuilder.*` background work, `rekey.*` changes to the login key).
  Screens: `client/desktop/hardwarekeydialog.*`, `touchprompt.*`, and changes
  in `loginwindow.cpp` and `changemasterpassword.cpp`.
- Device settings bytes (16 bytes, stored on the Signet): byte 0 is the
  recipe (`1` = password, `2` = password + YubiKey). Bytes 1-4 are the scrypt
  settings (log2 N, r as 2 bytes, p). For recipe 2, byte 5 is the slot, byte
  6 is the padding mode (`1` = the slot ignores trailing padding, `2` = it
  reads all 64 bytes), byte 7 is the challenge recipe (`1` = from the salt,
  `2` = from the salt and the scrambled password; new settings always get
  `2`), and the rest are 0. The app refuses scrypt settings below log2 N = 15
  (unlock time 4) and the oldest fixed recipe `0`.
- Challenge, recipe `2`: `HMAC-SHA256(scrypt(password, salt), "signet-yubikey-challenge-v2" || salt)`.
  Recipe `1`: `HMAC-SHA256(salt, "signet-yubikey-challenge-v1")`. Both are
  padded to 64 bytes with a byte that differs from their last byte.
- Login key: `HMAC-SHA256(scrypt(password, salt), "signet-yubikey-login-v1" || response)`.
- The Signet firmware isn't changed. It already treats the login key as an
  opaque 32-byte AES key and stores the settings bytes as they are.
- Android has no libgcrypt, so it builds `loginkey.cpp` with
  `HWKEY_QT_CRYPTO` (Qt's HMAC and the system's random source). The tests
  run both ways (`qmake CONFIG+=qt_crypto`) against fixed known answers, so
  both give the same login key byte for byte.
- Over NFC the app sends the same smart-card commands as the desktop's
  PC/SC fallback: select `A0 00 00 05 27 20 01`, `00 01 10 00 04` (serial),
  then `00 01 38 00 40` (slot 2; `30` for slot 1) with the 64-byte challenge.
- Tests: `client/tests/hwkey/` (see HOW-TO-BUILD.md).
- KeePassXC's smart-card YubiKey driver and Yubico's yubikey-manager
  (`yubikit/core/otp.py`) were used as references for the commands, frame
  format and padding. No code was copied.
- Over USB smart-card (CCID), a touch-required slot answers `69 85` straight
  away instead of waiting, which is why the keyboard interface comes first.
