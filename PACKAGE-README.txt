Pulvis VST3 1.0 · Windows x64
English / 简体中文 / Русский
Copyright © 2026 Zhang Shengwei · PSAL-1.0 · audit candidate

ENGLISH

Close the DAW. Run Pulvis-VST3-1.0-windows-x64.exe to install all three
plugins. To uninstall, use Settings > Apps > Installed apps. Remove older
manual copies from other scanned folders first. The installer does not
remove your projects or WAV files.

For a manual ZIP installation, copy each complete .vst3 folder into one
scanned location.
C:\Program Files\Common Files\VST3
%LOCALAPPDATA%\Programs\Common\VST3 also works in hosts that scan it.
Keep one copy of each plugin. Rescan and search for Pulvis.

Freeze FX is a mono or stereo effect. Record input, press Capture to play a
snapshot of up to eight seconds, then adjust Dry / Wet. The project saves
the captured mono audio. Live returns to the incoming signal.

Grain Osc and Grain Sample need VST3 instrument tracks with MIDI input.
Hold a note to play Osc. For Sample, double-click one of eight slots or
drop a WAV on it. Use Locate for an identical file and Replace for another.
The project stores paths, SHA-256 hashes and root notes. Keep the WAVs.
The previous combined Grain Instrument remains necessary for its projects.

Click the language button to switch languages or open ⋯ → Language.
Shift-drag for precision, Alt-click to enter a value, double-click to reset.

简体中文

关闭宿主，双击 Pulvis-VST3-1.0-windows-x64.exe 安装三款插件。
可在“设置 → 应用 → 已安装的应用”中卸载。请先移走其他扫描目录中手动安装
的旧副本。卸载不会删除工程或 WAV。

如果使用 ZIP 手动安装，将三个完整的 .vst3 文件夹复制到一个扫描目录。
C:\Program Files\Common Files\VST3
如果宿主支持用户目录，也可使用 %LOCALAPPDATA%\Programs\Common\VST3。
每款插件只保留一份，重新扫描后搜索 Pulvis。

Freeze FX 用于单声道或立体声音频轨。先输入音频，点击“捕捉”播放最近
最多 8 秒的快照，再调节干湿比例。工程保存单声道快照。“实时”切回输入。

Grain Osc 和 Grain Sample 需要能接收 MIDI 的 VST3 乐器轨。按住音符即可
演奏 Osc。Sample 有 8 个槽，双击槽或拖入 WAV。用“定位”重新连接相同的
文件，用“替换”加载新文件。工程记录路径、SHA-256 和根音，请保留原始 WAV。
使用旧版合并乐器 Grain Instrument 的工程仍需保留旧插件。

点击语言按钮或打开 ⋯ → Language → 简体中文。按住 Shift 拖动可微调，
Alt 加单击可输入数值，双击旋钮恢复默认值。

РУССКИЙ

Закройте DAW. Запустите Pulvis-VST3-1.0-windows-x64.exe для установки
трёх плагинов. Удалить их можно в разделе «Параметры → Приложения →
Установленные приложения». Сначала уберите старые копии из других папок
сканирования. Деинсталлятор сохраняет ваши проекты и WAV.

При ручной установке из ZIP скопируйте три папки .vst3 целиком в один каталог.
C:\Program Files\Common Files\VST3
Если DAW сканирует %LOCALAPPDATA%\Programs\Common\VST3, подойдёт и он.
Оставьте одну копию каждого плагина. Обновите список и найдите Pulvis.

Freeze FX обрабатывает моно- и стереосигнал. Подайте звук и нажмите
«Снимок», чтобы воспроизвести последние восемь секунд или меньше.
Отрегулируйте «Смесь». Монофонический снимок сохраняется в проекте.
Кнопка «Вход» возвращает текущий сигнал.

Для Grain Osc и Grain Sample нужны инструментальные дорожки VST3 с MIDI.
Удерживайте ноту для игры на Osc. В Sample дважды нажмите на один из восьми
слотов или перетащите в него WAV. «Найти» проверяет исходный файл,
«Заменить» загружает другой. Проект сохраняет пути, SHA-256 и основные ноты.
Сохраните сами WAV-файлы. Старым проектам с Grain Instrument по-прежнему
нужен этот плагин.

Нажмите кнопку языка или выберите ⋯ → Language → Русский.
Shift позволяет точно настроить ручку, Alt и щелчок открывают ввод числа.
Двойной щелчок возвращает значение по умолчанию.

WAV · RIFF/WAVE · PCM 8/16/24/32 · IEEE float 32/64 · WAVE_FORMAT_EXTENSIBLE
8–384 kHz · 1–8 channels · first channel / 第一声道 / первый канал
60 s · 256 MiB per file / 每个文件 / на файл

Pulvis Source-Available License v1.0 · LICENSE
Third-party notices / 第三方声明 / Лицензии сторонних компонентов
Contents\Resources\licenses\SOURCES.md
Source / 源码 / Исходный код
Csound source / Csound 源码 / Исходный код Csound
Contents/Resources/licenses/Csound-source.zip
Pulvis source / 项目源码 / Исходный код Pulvis
https://github.com/NJyutong/pulvis-vst

Copy the PV activation code and select Settings > License Manager > Activate > Paste & activate. File import is optional.

The three plugins share one random local license ID per OS account, created when an editor first opens, including for free users. Commercial activation requires an exact match of this ID, a computer-name digest and a device digest derived from Windows MachineGuid or macOS platform UUID. The device identifier is read locally for commercial requests and checks. When you choose Paste & activate, the plugin sends your activation code, local ID and computer-name and device digests to the Pulvis service on Cloudflare. The service stores the signed grant (holder, agreement reference, scope, versions and term), binding and activation time. The issuer can view the binding and activation time. Periodic status checks send only a serial digest. Cloudflare also processes connection IP addresses. No raw device identifier, computer name, project or audio is sent. Offline use retains the last verified status and the original expiry. A computer rename requires certificate reissue for the same grant without repurchase. Free use continues offline.

复制 PV 激活码，依次选择“设置 → 授权管理 → 立即激活 → 粘贴并激活”。无需导入文件。

首次打开插件界面时，系统会自动为包括免费用户在内的所有用户随机生成本机许可证 ID。同一系统账户下的三款插件共用该 ID。商业激活须逐字节核对本机许可证 ID、根据电脑名生成的机器码和根据 Windows MachineGuid 或 macOS 平台 UUID 生成的设备码。设备标识仅在申请和验证商业授权时于本地读取，不会自动上传。点击“粘贴并激活”后，插件向托管在 Cloudflare 的 Pulvis 服务提交激活码、本机 ID、电脑名摘要及设备标识摘要。服务保存签名授权（含持有人、合同代号、范围、版本及期限）、绑定信息及激活时间，签发器可查询绑定信息和激活时间。后续状态查询仅发送证书编号摘要。Cloudflare 也会处理连接 IP 地址。插件不上传原始设备标识、电脑名、工程或音频。断网期间沿用上次验证的状态，原到期日不变。电脑改名后可申请补发原授权范围内的证书，无需重复购买。免费用户仍可离线使用。

Скопируйте код PV и выберите «Настройки → Лицензии → Активировать → Вставить и активировать».

При первом открытии окна плагина для всех пользователей, включая пользователей бесплатной версии, создаётся случайный локальный идентификатор лицензии. Он общий для трёх плагинов в пределах одной учётной записи ОС. Для коммерческой активации требуется побайтовое совпадение этого идентификатора, хеша имени компьютера и хеша идентификатора устройства (MachineGuid в Windows или UUID платформы в macOS). Идентификатор устройства считывается локально только при запросе и проверке коммерческой лицензии. При нажатии «Вставить и активировать» плагин передаёт сервису Pulvis на Cloudflare код активации, локальный ID и хеши имени компьютера и идентификатора устройства. Сервис хранит подписанное разрешение (владелец, номер договора, объём прав, версии и срок), данные привязки и время активации. Издатель видит привязку и время активации. Для проверки статуса передаётся только хеш номера сертификата. Cloudflare также обрабатывает IP-адрес. Имя компьютера, исходный идентификатор устройства, проекты и аудио не передаются. Без сети сохраняются последний проверенный статус и исходный срок действия. При переименовании компьютера можно запросить новый сертификат на прежних условиях без повторной покупки. Бесплатное использование по-прежнему доступно без подключения к интернету.
