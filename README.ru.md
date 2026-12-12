<p align="center">
  <img src="docs/img/icon.png" alt="privacy_screen" width="128" height="128">
</p>

<h1 align="center">privacy_screen</h1>

<p align="center"><b>Односторонняя приватность экрана для хоста удалённой сессии в Windows.</b></p>

<p align="center">Устанавливается на машину, которой управляют удалённо. Во время сессии локальный монитор хоста скрыт, чтобы люди физически за этим ПК не видели, с чем работает удалённый оператор. Оператор, подключённый через AnyDesk, RustDesk, TeamViewer или Chrome Remote Desktop, продолжает видеть рабочий стол и работать как обычно.</p>

<p align="center">
  <a href="LICENSE"><img alt="License Apache 2.0" src="https://img.shields.io/badge/license-Apache%202.0-blue"></a>
  <img alt="Platform Windows 10/11" src="https://img.shields.io/badge/platform-Windows%2010%20%2F%2011-0078D4">
  <img alt="C++23" src="https://img.shields.io/badge/C%2B%2B-23-00599C">
  <a href="https://github.com/shawtyknowmyname/privacy_screen/releases/tag/v1.1.0"><img alt="Release 1.1.0" src="https://img.shields.io/badge/release-1.1.0-brightgreen"></a>
  <a href="https://github.com/shawtyknowmyname/privacy_screen/actions/workflows/ci.yml"><img alt="CI" src="https://github.com/shawtyknowmyname/privacy_screen/actions/workflows/ci.yml/badge.svg?branch=main"></a>
</p>

<p align="center">
  <code>windows</code> <code>C++23</code> <code>overlay</code> <code>privacy</code> <code>remote-desktop</code> <code>apache-2.0</code>
</p>

<p align="center"><a href="README.md">English version</a></p>

> Интерфейс самой программы на английском. На русском сейчас только документация.

---

## Как это работает

Пока включён privacy mode:

1. Полноэкранное чёрное окно растянуто на все подключённые мониторы и закрывает весь рабочий стол на стороне хоста.
2. Окно помечено флагом `WDA_EXCLUDEFROMCAPTURE`, поэтому композитор DWM исключает его из кадра, который получают API захвата экрана. AnyDesk, RustDesk, TeamViewer, Chrome Remote Desktop, OBS и встроенные "Ножницы" получают настоящий рабочий стол без overlay.
3. На ноутбуке, где Windows умеет менять яркость встроенной панели, подсветка уходит в ноль, чтобы панель не светилась. Она возвращается, когда privacy mode выключается, перед сном и при выходе из системы. Если программа упала или её закрыли через диспетчер задач, пока подсветка была выключена, подсветку вернёт следующий запуск.

По умолчанию активация автоматическая: overlay поднимается, когда одна из поддерживаемых удалёнок открывает сессию на хосте, и опускается, когда сессия заканчивается. Ручное управление - глобальный хоткей `Ctrl + Alt + B` и меню трея.

Overlay сквозной для кликов. Пользователь за хостом может продолжать работать с рабочим столом, просто не видит его. Это осознанное свойство: зависший overlay не мешает дотянуться до иконки трея или нажать хоткей, то есть хозяин машины никогда не оказывается заперт на своём же ПК.

---

> [!IMPORTANT]
> Для запуска нужны права администратора (один UAC при старте). Без них overlay не сможет перекрывать Alt+Tab / Win+Tab / меню Пуск.

> [!WARNING]
> К каждому релизу прилагается собранный `privacy_screen.exe`, но он не подписан, поэтому SmartScreen и часть антивирусов покажут предупреждение при первом запуске. Как нажать "Выполнить всё равно" - [docs/troubleshooting.md](docs/troubleshooting.md).

---

## На чём проверено

Каждая строка со статусом "работает" проверена вживую: входящая сессия, overlay поднялся после Accept, опустился после отключения.

| Инструмент | Как ловим | Статус |
|---|---|---|
| Chrome Remote Desktop | имя процесса (`remoting_desktop.exe`) | работает |
| AnyDesk | класс окна `ad_watermark#NN` | работает |
| RustDesk | количество процессов (`rustdesk.exe` >= 3) | работает |
| TeamViewer | класс окна `TV_ControlWin` | работает |
| Parsec, MeshCentral, VNC | имя процесса (список редактируется) | в дефолтном списке, лично не проверялось |
| Remote Desktop (mstsc) | Windows сообщает, что сессия удалённая | ловится, вживую не проверялось |

Остальное добавляется в Settings, в списке "Also count these programs as remote sessions".

---

## Быстрый старт

```powershell
# один раз собрать
$env:VCPKG_ROOT = "C:\path\to\vcpkg"
cmake --preset default
cmake --build --preset release

# запустить
.\build\src\Release\privacy_screen.exe
```

Появится иконка в трее. Режим по умолчанию - `Auto-detect`. Всё.

<details>
<summary>Подробная установка (требования, куда класть, автозапуск)</summary>

См. [docs/install.md](docs/install.md). Если коротко:

- Нужно: Windows 10 20H2+ или Windows 11, Visual Studio 2022 с компонентом C++, CMake 3.25+, Ninja, vcpkg.
- Собрать: `cmake --preset default && cmake --build --preset release`.
- Положить `privacy_screen.exe` куда удобно: под пользователя в `%LOCALAPPDATA%\privacy_screen\` или для всей машины в `C:\Program Files\privacy_screen\`.
- Автостарт включается в меню трея.

</details>

---

## Как пользоваться

Запустить, подтвердить UAC - всё. Из меню трея:

- **Turn privacy mode on / off** - затемнить или вернуть локальный экран руками. Подпись показывает, что произойдёт.
- **Auto-detect remote sessions** - по умолчанию включено. Overlay следует за удалённой сессией.
- **Show status indicator** - маленькая плашка "PRIVACY MODE ON" вверху основного монитора. Видна только удалённой стороне. По умолчанию включено.
- **Start with Windows** - регистрирует задачу планировщика, которая запускает этот exe при входе в систему.
- **Settings** - когда включается privacy mode, задержки и дополнительные программы автоматического режима, плашка, Start with Windows.
- **About / Exit**.

### Хоткеи

| Сочетание | Эффект |
|---|---|
| `Ctrl + Alt + B` | Включить или выключить privacy mode |

В текущих релизах сочетание одно и зашито в код. Настраиваемый хоткей - в плане.

### Настройки

Настройки лежат в `HKCU\Software\privacy_screen`, кроме Start with Windows: эта настройка и есть задача планировщика. Резервная копия:

```powershell
reg export HKCU\Software\privacy_screen backup.reg
```

| Параметр в Settings | По умолчанию | Что делает |
|---|---|---|
| Turn privacy mode on | Automatically during remote sessions | Либо только по `Ctrl + Alt + B` или из меню трея, либо всегда |
| Turn on after a session starts | 1500 ms | Сколько сессия должна быть видна детектором до поднятия |
| Turn off after it ends | 1500 ms | Сколько детектор должен молчать до опускания |
| Also count these programs as remote sessions | Chrome Remote Desktop, Parsec, MeshCentral, VNC | Программы, чей запущенный exe считается удалённой сессией |
| Show "PRIVACY MODE ON" to the remote viewer | on | Плашка вверху экрана для удалённой стороны |
| Start with Windows | off | Регистрирует задачу планировщика `Privacy Screen` (при входе, с наивысшими правами) |

Короткие переходы во включение и выключение privacy mode (по 300 ms) меняются только в реестре.

---

## Как убедиться, что работает

Overlay должен быть виден на физическом мониторе хоста и невидим для API захвата экрана. Чтобы проверить обе стороны, после активации overlay на хосте:

- Откройте удалённую сессию к хосту (со своей машины, привычным инструментом). Удалённо виден настоящий рабочий стол и плашка "PRIVACY MODE ON" вверху; физический монитор хоста чёрный.
- Прямо на хосте: `Win + Shift + S`, снимок на весь экран. На снимке - рабочий стол, чёрного overlay нет. OBS с источником Display Capture показывает то же самое. Это подтверждает, что overlay корректно исключён из API захвата.

---

<details>
<summary>Удаление</summary>

1. Правый клик по иконке трея, снять галку **Start with Windows**, если стоит, затем Exit.
2. Если приложение уже закрыто, а автостарт был включён, выполнить в консоли от администратора: `schtasks /delete /tn "Privacy Screen" /f` (`PrivacyScreen_Autostart` для версий до 1.1.0)
3. Настройки: `reg delete "HKCU\Software\privacy_screen" /f`
4. Удалить exe и папку `%LOCALAPPDATA%\privacy_screen\logs` с логами и дампами падений.

</details>

<details>
<summary>Ограничения</summary>

- **Ввод не блокируется.** Overlay сквозной для кликов - это осознанно, чтобы зависший overlay никого не запирал. Человек за клавиатурой хоста не видит экран, но может продолжать печатать и кликать, влияя на систему.
- **Это не защита конфиденциальности в строгом смысле.** `WDA_EXCLUDEFROMCAPTURE` - слой приватности, а не контроль конфиденциальности. Тот, у кого на хосте есть права администратора и подходящие kernel-level инструменты захвата, может получить настоящий кадр в обход overlay.
- **Service-mode установка удалёнок.** Специализированные детекторы AnyDesk / RustDesk / TeamViewer рассчитаны на user-mode установку. Service-mode даёт более высокую базовую линию и может ложно сработать на prompt Accept. Обход: выключить auto-detect в меню трея.
- **Исходящие сессии с хоста.** Если кто-то на стороне хоста сам запускает одну из поддерживаемых удалёнок и подключается к третьей машине, детектор может поднять overlay на хосте. Обход: выключить auto-detect или сбросить хоткеем.

Полная модель угроз - [docs/threat-model.md](docs/threat-model.md).

</details>

---

## Документация

- [docs/install.md](docs/install.md) - пошаговая сборка из исходников
- [docs/architecture.md](docs/architecture.md) - как устроены overlay, детекторы, policy и state machine
- [docs/threat-model.md](docs/threat-model.md) - от чего защищает и от чего нет
- [docs/tested.md](docs/tested.md) - полная матрица совместимости
- [docs/troubleshooting.md](docs/troubleshooting.md) - SmartScreen, конфликт хоткея, залипший overlay
- [CHANGELOG.md](CHANGELOG.md), [CONTRIBUTING.md](CONTRIBUTING.md), [SECURITY.md](SECURITY.md)

## Лицензия

Apache License, Version 2.0. См. [LICENSE](LICENSE) и [NOTICE](NOTICE). Канонический текст - английский.
