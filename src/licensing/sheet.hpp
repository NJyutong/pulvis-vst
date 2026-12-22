#pragma once
#include "sync.hpp"
#include "../panel.hpp"
#include <ctime>
namespace pulvis::panel {
struct LicenseSheet {
    licensing::Manager manager;
    bool confirming=false,copied=false,online=false;
    using S=licensing::Status;
    LicenseSheet(){manager.initialize();}
    unsigned generation=0;
    bool refresh(){
        auto value=licensing::syncGeneration();
        if(value==generation)return false;
        generation=value;
        auto message=manager.message;
        if(message==S::Connecting)message=licensing::activationResult();
        manager.load();
        if(manager.message==S::Personal)manager.message=message;
        return true;
    }
    void open(){generation=licensing::syncGeneration();online=confirming=copied=false;manager.load();}
    void click(int x,int y,int language,int& overlay){
        if(x<114||x>=686||y<54||y>=426||(x>635&&y<99)){overlay=1;return;}
        if(manager.message==S::Connecting)return;
        if(online){
            online=false;
            if(y>=310&&y<351&&x>=134&&x<392)
                manager.message=licensing::requestActivation(licensing::clipboardCode());
            else if(y>=310&&y<351&&x>=402&&x<666)
                manager.importFile(licensing::pickCertificate(language));
            return;
        }
        bool remove=confirming;
        confirming=copied=false;
        try{
            if(x>=545&&x<668&&y>=105&&y<130&&!manager.binding.empty()){
                auto code=manager.activationCode();
                copied=!code.empty()&&licensing::copyBinding(code);
                if(!copied)manager.message=S::Storage;
                return;
            }
            if(y>=366&&y<400&&x>=134&&x<666){
                switch((x-134)/133){
                    case 0:online=true;break;
                    case 1:licensing::openTerms(language);break;
                    case 2:if(*licensing::contactURL)licensing::contact();break;
                    case 3:if(remove)manager.remove();else confirming=true;break;
                }
            }else if(y>=316&&y<349&&x>=134&&x<666&&manager.current.status==S::Personal)
                manager.declareEmerging();
        }catch(...){manager.message=S::Storage;}
    }
    void draw(Canvas& dc,const Type& font,Theme theme,int language)const{
        auto tr=[&](auto a,auto b,auto c){return localized(language,a,b,c);};
        auto& cert=manager.current;
        auto state=cert.status;
        if(cert.expires&&std::time(nullptr)>=cert.expires)state=S::Expired;
        auto status=[&](S s){
            switch(s){
            case S::Connecting:return tr(L"Activating…",L"正在联网激活…",L"Активация…");
            case S::InvalidCode:return tr(L"Copy a valid PV code first",L"请先复制完整有效的 PV 激活码",L"Скопируйте действующий код PV");
            case S::Network:return tr(L"Connection failed · retry",L"连接失败，请重试",L"Нет связи, повторите попытку");
            case S::Occupied:return tr(L"Already bound to another device",L"已绑定其他设备，请联系换机",L"Код привязан к другому устройству");
            case S::Personal:return tr(L"Free",L"免费",L"Бесплатно");
            case S::Emerging:return tr(L"Self-declared",L"已自主申报",L"По заявлению пользователя");
            case S::Valid:return tr(L"Verified offline",L"离线验签通过",L"Подпись проверена");
            case S::UnknownKey:return tr(L"Unknown signing key",L"未知签发公钥",L"Неизвестный ключ");
            case S::Scope:return tr(L"Product, scope or version mismatch",L"产品、范围或版本不符",L"Не совпадают продукт, права или версия");
            case S::Future:return tr(L"Not yet valid",L"尚未生效",L"Ещё не действует");
            case S::Revoked:return tr(L"Revoked",L"已吊销",L"Отозвана");
            case S::Stale:return tr(L"Older or duplicate update",L"已拒绝旧版或重复状态",L"Устаревшее обновление");
            case S::Updated:return tr(L"Status update saved",L"已保存授权状态更新",L"Статус обновлён");
            case S::Expired:return tr(L"Expired",L"已过期",L"Срок истёк");
            case S::BadSignature:return tr(L"Invalid signature",L"签名无效",L"Подпись недействительна");
            case S::Storage:return tr(L"Local file error",L"本地文件读写失败",L"Ошибка доступа к файлу");
            case S::Schema:return tr(L"Unsupported format",L"不支持的证书版本",L"Формат не поддерживается");
            case S::Binding:return tr(L"Device or installation changed · rebind required",L"设备、电脑名或本机 ID 不匹配，请重新绑定",L"Требуется повторная привязка");
            default:return tr(L"Damaged certificate",L"证书损坏",L"Файл повреждён");
            }
        };
        auto type=cert.type=="project"?tr(L"Commercial Project",L"单项目商业许可",L"Коммерческий проект"):
            cert.type=="artist"&&cert.expires?tr(L"Commercial Artist",L"音乐人商业许可",L"Музыкант"):
            cert.type=="artist"?tr(L"Commercial Artist · Lifetime",L"音乐人永久商业许可",L"Музыкант · бессрочно"):
            cert.type=="studio"&&cert.expires?tr(L"Commercial Studio",L"工作室商业许可",L"Студия"):
            cert.type=="studio"?tr(L"Commercial Studio · Lifetime",L"工作室永久商业许可",L"Студия · бессрочно"):
            cert.type=="enterprise"?tr(L"Enterprise",L"企业许可",L"Корпоративная"):
            cert.type=="oem"?tr(L"OEM / Integration",L"OEM / 集成",L"OEM / Интеграция"):
            state==S::Emerging?tr(L"Emerging Creator",L"新兴音乐创作者",L"Начинающий автор"):
            tr(L"Personal Free",L"个人免费",L"Личная бесплатная");
        fill(dc,0,0,800,480,RGB(16,17,19),.78f);
        roundBox(dc,114,54,572,372,12,RGB(32,33,37),raisedLine);
        text(dc,Face::bold13,134,81,tr(L"License Manager",L"授权管理",L"Управление лицензиями"),textHi);
        text(dc,Face::regular16,658,81,L"×",textMid,TA_CENTER);
        fill(dc,134,102,532,1,line);
        if(online){
            text(dc,Face::bold13,134,148,tr(L"Activate with a code",L"使用激活码",L"Активация по коду"),textHi);
            fitText(dc,font.normal,134,190,530,tr(L"Copy your PV code, then choose Paste & activate.",L"复制收到的 PV 激活码，再点击「粘贴并激活」。",L"Скопируйте код PV и нажмите «Вставить и активировать»."),textHi);
            fitText(dc,font.help,134,227,530,tr(L"Sends code, local ID and computer/device hashes to Pulvis via Cloudflare.",L"将通过 Cloudflare 向 Pulvis 提交激活码、本机 ID、电脑名和设备标识的摘要。",L"Cloudflare передаст код, ID установки и хеши имени и устройства."),textMid);
            fitText(dc,font.help,134,253,530,tr(L"First activation binds this device. You can use Pulvis offline afterwards.",L"首次激活绑定当前设备，之后可离线使用。点击空白处返回。",L"После привязки устройства можно работать без интернета."),textMid);
            fitText(dc,font.help,134,279,530,tr(L"Codes: Artist and Project only. Studio, Enterprise or OEM? Contact us.",L"激活码仅限个人音乐人和单项目。工作室、企业、OEM / 集成请联系权利人。",L"Коды для музыкантов и проектов. Студиям, компаниям и OEM — по запросу."),textMid);
            button(dc,font,134,310,258,41,tr(L"Paste & activate",L"粘贴并激活",L"Вставить и активировать"),textHi,theme.deep,theme.accent);
            button(dc,font,402,310,264,41,tr(L"Offline file",L"离线文件",L"Файл лицензии"));
            return;
        }
        text(dc,font.help,134,117,tr(L"Local license ID",L"本机授权 ID",L"Локальный ID"),textLo);
        fitText(dc,font.help,310,117,230,licensing::wide(manager.binding.substr(0,32)),textHi);
        button(dc,font,545,105,121,24,copied?tr(L"Copied",L"已复制",L"Скопировано"):
            tr(L"Copy binding",L"复制绑定码",L"Код привязки"),textHi,theme.deep,theme.accent);
        int y=142;
        auto row=[&](const wchar_t* label,std::wstring value){
            text(dc,font.help,134,y,label,textLo);
            fitText(dc,font.normal,310,y,350,value.empty()?L"—":value,textHi);
            y+=23;
        };
        row(tr(L"License",L"授权类型",L"Лицензия"),type);
        row(tr(L"Holder",L"持有人",L"Владелец"),licensing::wide(cert.holder));
        row(tr(L"Certificate ID",L"商业证书编号",L"Номер сертификата"),licensing::wide(cert.id));
        row(tr(L"Status",L"状态",L"Статус"),status(state));
        row(tr(L"Commercial rights",L"商业权限",L"Коммерческие права"),state==S::Valid?
            tr(L"Within agreement only",L"仅限协议约定范围",L"В пределах договора"):tr(L"See §4 exception",L"参见第 4 条商用例外",L"См. исключение в разд. 4"));
        row(tr(L"Scope",L"授权范围",L"Объём прав"),licensing::wide(cert.scope));
        wchar_t date[40]{};
        if(cert.expires){
            std::time_t t=cert.expires;
            std::tm utc{};
#ifdef _WIN32
            if(!gmtime_s(&utc,&t))
#else
            if(gmtime_r(&t,&utc))
#endif
                std::wcsftime(date,40,L"%Y-%m-%d %H:%M:%S UTC",&utc);
        }
        row(tr(L"Expires",L"有效期至",L"Срок действия"),cert.expires?date:
            state==S::Valid||state==S::Personal?tr(L"Perpetual",L"永久",L"Бессрочно"):L"—");
        if(manager.message!=S::Personal&&manager.message!=S::Valid)
            text(dc,font.help,134,305,status(manager.message),theme.soft);
        if(state==S::Personal)
            button(dc,font,134,316,532,33,tr(L"I meet §3 criteria · Declare Emerging Creator",L"我符合第 3 条条件，申报新兴创作者资格",L"Подтверждаю соответствие разделу 3 · Начинающий автор"),textHi,theme.deep,theme.accent);
        else if(state==S::Emerging)
            text(dc,font.help,134,332,tr(L"Over 20,000 followers on one platform? See §3 for the 90-day transition.",L"单平台超过 20,000 人后的 90 个自然日过渡期详见第 3 条。",L"Свыше 20 000 подписчиков на одной площадке — 90 дней по разделу 3."),textMid);
        else fitText(dc,font.help,134,332,524,licensing::wide(cert.agreement),textMid);
        button(dc,font,134,366,125,34,tr(L"Activate",L"立即激活",L"Активировать"));
        button(dc,font,267,366,125,34,tr(L"Agreement",L"查看协议",L"Соглашение"));
        button(dc,font,400,366,125,34,*licensing::contactURL?tr(L"Contact",L"商业联系",L"Связаться"):tr(L"Contact · TBA",L"联系待公布",L"Контакты позже"));
        button(dc,font,533,366,125,34,confirming?tr(L"Confirm?",L"确认移除？",L"Подтвердить?"):tr(L"Remove",L"移除本地授权",L"Удалить"));
    }
};
}
