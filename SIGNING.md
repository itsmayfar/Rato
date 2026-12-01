# Подпись Apple Developer ID (macOS)

Пока секретов нет, сборка подписывается «ad-hoc» и покупатели видят предупреждение Gatekeeper
(«Open Anyway» в настройках). Как только добавишь секреты ниже, CI сам подпишет плагины
сертификатом Developer ID, подпишет установщик и отправит его на нотаризацию Apple —
предупреждение исчезнет.

## 1. Аккаунт
Apple Developer Program — 99 $ в год: https://developer.apple.com/programs/
Один аккаунт подходит для всех твоих будущих продуктов.

## 2. Два сертификата (на Mac, в Xcode)
Xcode → Settings → Accounts → твой Apple ID → Manage Certificates → «+»:
- **Developer ID Application** (подписывает VST3 / AU / приложение)
- **Developer ID Installer** (подписывает .pkg установщик)

Потом в «Связке ключей» (Keychain Access) → «Мои сертификаты» выдели оба,
правый клик → «Экспортировать 2 объекта…» → формат .p12 → придумай пароль.
Если экспортируешь по отдельности — получится два файла .p12 с одинаковым паролем.

## 3. Пароль для приложения
https://account.apple.com → Вход и безопасность → Пароли приложений → создать (например «RATO CI»).

## 4. Секреты в GitHub
Репозиторий → Settings → Secrets and variables → Actions → New repository secret:

| Имя | Что вставить |
|---|---|
| `MACOS_CERT_P12` | содержимое `base64 -i developer_id_application.p12 \| pbcopy` (или общий .p12 с двумя сертификатами) |
| `MACOS_INSTALLER_P12` | `base64 -i developer_id_installer.p12 \| pbcopy` (не нужно, если оба в одном .p12) |
| `MACOS_CERT_PASSWORD` | пароль от .p12 |
| `APPLE_ID` | e-mail Apple ID |
| `APPLE_TEAM_ID` | Team ID (10 символов, developer.apple.com → Membership) |
| `APPLE_APP_PASSWORD` | пароль приложения из шага 3 |

Никогда не отправляй эти файлы и пароли в чат — только в GitHub Secrets.

## Windows
Для Windows подпись не обязательна: SmartScreen покажет «Windows protected your PC» →
«Подробнее» → «Выполнить в любом случае». Убрать это можно сертификатом подписи кода
(например, Azure Trusted Signing, ~10 $/мес) — можно добавить позже.
