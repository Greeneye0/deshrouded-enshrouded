#pragma once
// The menu's words in every language Enshrouded supports. UTF-8; build with /utf-8.
// The game's own word for the Shroud in each language (its loca tables, read offline with tools/loca_words.py: key
// 0x50a90035 "The Shroud", 0x33f9a06c "Time in the Shroud"; 0x4e662c7e "Fast Travel" inside FastTravel). Where the game has the word itself (On, Off, Close) its
// own text is shown instead (menu.h: GameText); these are the fallback and the rest.
#include <cstdint>
#include <cstring>
#include <string>
#include <string_view>

namespace deshrouded::text {

enum class Lang : uint8_t { en, fr, it, de, es, ja, ko, pl, pt, ru, zhHans, zhHant, tr, uk, th, count };
inline constexpr const char* kCodes[] = {"en", "fr", "it", "de", "es", "ja", "ko", "pl", "pt", "ru", "zh-hans", "zh-hant", "tr", "uk", "th"};

enum Id { Deshrouded, On, Off, MapOnly, ShroudFog, MapShroud, Unlimited, AlsoDeadly, FastTravel, Close, TurnedOn, TurnedOff, NoShroud, ServerMissing, ServerOff, KeepCleared, WholeArea, CountEarlier,
    HelpFirst, // from here on: help_strings.h, what the pane beside the settings says
    Current = HelpFirst, Default, ToggleTip, ClickTip, SetBy, ServerToo, HostOnly, HelpEnabled, HelpNoShroud, HelpMapOnly, HelpFog, HelpMapShroud,
    HelpUnlimited, HelpDeadly, HelpTravel, HelpKeep, HelpArea, HelpEarlier, IdCount };

inline constexpr const char* kTexts[size_t(Lang::count)][HelpFirst] = {
    // en
    {"Deshrouded", "On", "Off", "Only on the map", "Shroud fog", "Shroud on the map", "Unlimited time in the Shroud", "Also in deadly Shroud", "Fast Travel in the Shroud", "Close", "Deshrouded is now on.", "Deshrouded is now off.", "No Shroud at all", "This server doesn't have Deshrouded: only the fog is removed.", "No Shroud at all is off on this server: its own settings apply.", "Cleared Shroud stays gone", "Shroud Root Progress", "Count earlier roots"},
    // fr
    {"Deshrouded", "Activé", "Désactivé", "Seulement sur la carte", "Brouillard de la Brume", "Brume sur la carte", "Temps illimité dans la Brume", "Brume mortelle aussi", "Voyage rapide dans la Brume", "Fermer", "Deshrouded est maintenant activé.", "Deshrouded est maintenant désactivé.", "Aucune Brume", "Ce serveur n'a pas Deshrouded : seul le brouillard est supprimé.", "« Aucune Brume » est désactivé sur ce serveur : ses réglages s'appliquent.", "Brume dissipée pour de bon", "Progrès : Racines de Brume", "Racines passées aussi"},
    // it
    {"Deshrouded", "Attivo", "Disattivo", "Solo sulla mappa", "Nebbia del Manto", "Manto sulla mappa", "Tempo illimitato nel Manto", "Anche nel Manto letale", "Spostamento rapido", "Chiudi", "Deshrouded è ora attivo.", "Deshrouded è ora disattivato.", "Nessun Manto", "Questo server non ha Deshrouded: viene rimossa solo la nebbia.", "«Nessun Manto» è disattivato su questo server: valgono le sue impostazioni.", "Il Manto rimosso non ritorna", "Progressi Radici del Manto", "Conta le radici precedenti"},
    // de
    {"Deshrouded", "An", "Aus", "Nur auf der Karte", "Miasma-Nebel", "Miasma auf der Karte", "Unbegrenzte Zeit im Miasma", "Auch im tödlichen Miasma", "Schnellreise im Miasma", "Schließen", "Deshrouded ist jetzt an.", "Deshrouded ist jetzt aus.", "Gar kein Miasma", "Dieser Server hat Deshrouded nicht: Nur der Nebel wird entfernt.", "„Gar kein Miasma“ ist auf diesem Server aus: Es gelten seine Einstellungen.", "Miasma bleibt entfernt", "Miasmawurzel-Fortschritt", "Frühere Wurzeln zählen"},
    // es
    {"Deshrouded", "Activado", "Desactivado", "Solo en el mapa", "Niebla del Velo", "Velo en el mapa", "Tiempo ilimitado en el Velo", "También en el Velo mortal", "Viaje rápido en el Velo", "Cerrar", "Deshrouded está activado.", "Deshrouded está desactivado.", "Sin Velo", "Este servidor no tiene Deshrouded: solo se elimina la niebla.", "«Sin Velo» está desactivado en este servidor: se aplican sus ajustes.", "El Velo eliminado no vuelve", "Progreso de Raíces del Velo", "Contar raíces anteriores"},
    // ja
    {"Deshrouded", "オン", "オフ", "マップのみ", "シュラウドの霧", "マップ上のシュラウド", "シュラウド内の時間無制限", "致死のシュラウドにも適用", "ファストトラベルを許可", "閉じる", "Deshroudedをオンにしました。", "Deshroudedをオフにしました。", "シュラウドを完全になくす", "このサーバーにはDeshroudedがないため、霧だけが消えます。", "このサーバーでは「シュラウドを完全になくす」がオフです。サーバーの設定が適用されます。", "消えたシュラウドは戻らない", "シュラウドの根の進行度", "以前に破壊した根も数える"},
    // ko
    {"Deshrouded", "켜짐", "꺼짐", "지도에만", "어둠의 장막 안개", "지도의 어둠의 장막", "어둠의 장막에서 무제한 체류", "치명적인 장막에도 적용", "어둠의 장막에서 빠른 이동", "닫기", "Deshrouded가 켜졌습니다.", "Deshrouded가 꺼졌습니다.", "어둠의 장막 완전히 제거", "이 서버에는 Deshrouded가 없어 안개만 제거됩니다.", "이 서버에서는 '어둠의 장막 완전히 제거'가 꺼져 있어 서버 설정이 적용됩니다.", "걷힌 장막이 돌아오지 않음", "어둠의 장막 뿌리 진행도", "이전에 파괴한 뿌리도 포함"},
    // pl
    {"Deshrouded", "Wł.", "Wył.", "Tylko na mapie", "Gęstość Mgły", "Mgła na mapie", "Nieograniczony czas we Mgle", "Także w zabójczej Mgle", "Szybka podróż we Mgle", "Zamknij", "Deshrouded jest teraz włączony.", "Deshrouded jest teraz wyłączony.", "Całkowity brak Mgły", "Ten serwer nie ma moda Deshrouded: znika tylko mgła widoczna na ekranie.", "„Całkowity brak Mgły” jest wyłączony na tym serwerze: obowiązują jego ustawienia.", "Usunięta Mgła nie wraca", "Postęp Korzeni Mgły", "Licz dawne korzenie"},
    // pt
    {"Deshrouded", "Ativado", "Desativado", "Apenas no mapa", "Névoa da Mortalha", "Mortalha no mapa", "Tempo ilimitado na Mortalha", "E na Mortalha mortal", "Viagem Rápida na Mortalha", "Fechar", "Deshrouded agora está ativado.", "Deshrouded agora está desativado.", "Sem Mortalha", "Este servidor não tem o Deshrouded: só a névoa é removida.", "“Sem Mortalha” está desativado neste servidor: valem as configurações dele.", "Mortalha removida não volta", "Progresso das Raízes", "Contar raízes anteriores"},
    // ru
    {"Deshrouded", "Вкл.", "Выкл.", "Только на карте", "Туман Пелены", "Пелена на карте", "Время без ограничений", "И в смертельной Пелене", "Быстрое перемещение", "Закрыть", "Мод Deshrouded включён.", "Мод Deshrouded выключен.", "Совсем без Пелены", "На этом сервере нет Deshrouded: убирается только туман.", "«Совсем без Пелены» выключено на этом сервере: действуют его настройки.", "Пелена не возвращается", "Прогресс Корней Пелены", "Учесть прежние корни"},
    // zh-hans
    {"Deshrouded", "开", "关", "仅地图", "瘴气雾", "地图上的瘴气", "瘴气中停留时间无限", "致命瘴气中同样生效", "瘴气中快速移动", "关闭", "Deshrouded 已开启。", "Deshrouded 已关闭。", "完全没有瘴气", "此服务器没有安装 Deshrouded：只会去除雾气。", "此服务器已关闭“完全没有瘴气”：以服务器的设置为准。", "已清除的瘴气不再出现", "瘴气根进度", "计入以前摧毁的根"},
    // zh-hant
    {"Deshrouded", "開", "關", "僅地圖", "瘴氣霧", "地圖上的瘴氣", "瘴氣中停留時間無限", "致命瘴氣中同樣生效", "瘴氣中快速旅行", "關閉", "Deshrouded 已開啟。", "Deshrouded 已關閉。", "完全沒有瘴氣", "此伺服器沒有安裝 Deshrouded：只會去除霧氣。", "此伺服器已關閉「完全沒有瘴氣」：以伺服器的設定為準。", "已清除的瘴氣不再出現", "瘴氣根進度", "計入以前摧毀的根"},
    // tr
    {"Deshrouded", "Açık", "Kapalı", "Yalnızca haritada", "Pus sisi", "Haritada Pus", "Pus'ta sınırsız süre", "Ölümcül Pus'ta da", "Pus'ta Hızlı Seyahat", "Kapat", "Deshrouded açıldı.", "Deshrouded kapatıldı.", "Hiç Pus olmasın", "Bu sunucuda Deshrouded yok: yalnızca sis kaldırılır.", "“Hiç Pus olmasın” bu sunucuda kapalı: sunucunun ayarları geçerli.", "Temizlenen Pus geri gelmez", "Pus Kökü İlerlemesi", "Önceki kökleri de say"},
    // uk
    {"Deshrouded", "Увімк.", "Вимк.", "Лише на мапі", "Туман Савану", "Саван на мапі", "Необмежений час у Савані", "І в смертельному Савані", "Швидка подорож у Савані", "Закрити", "Мод Deshrouded увімкнено.", "Мод Deshrouded вимкнено.", "Зовсім без Савану", "На цьому сервері немає Deshrouded: прибирається лише туман.", "«Зовсім без Савану» вимкнено на цьому сервері: діють його налаштування.", "Саван не повертається", "Прогрес Коренів Савану", "Рахувати давні корені"},
    // th
    {"Deshrouded", "เปิด", "ปิด", "เฉพาะบนแผนที่", "หมอกชราวด์", "ชราวด์บนแผนที่", "อยู่ในชราวด์ได้ไม่จำกัดเวลา", "รวมถึงชราวด์อันตรายถึงตาย", "วาร์ปในชราวด์", "ปิด", "เปิดใช้งาน Deshrouded แล้ว", "ปิดใช้งาน Deshrouded แล้ว", "ไม่มีชราวด์เลย", "เซิร์ฟเวอร์นี้ไม่มี Deshrouded จึงลบได้เฉพาะหมอก", "เซิร์ฟเวอร์นี้ปิด “ไม่มีชราวด์เลย” ไว้ จึงใช้การตั้งค่าของเซิร์ฟเวอร์", "ชราวด์ที่ถูกกำจัดจะไม่กลับมา", "ความคืบหน้าเหง้าชราวด์", "นับเหง้าที่ทำลายก่อนหน้า"},
};

#include "help_strings.h"

inline const char* Get(Lang lang, Id id) {
    const size_t l = size_t(lang) < size_t(Lang::count) ? size_t(lang) : 0;
    return id < HelpFirst ? kTexts[l][id] : kHelp[l][id - HelpFirst];
}

// "auto" (or anything unknown) is -1; otherwise the language with that code ("de", "zh-hans").
inline int ParseCode(std::string_view code) {
    std::string lower;
    for (char c : code)
        if (c != ' ' && c != '\t') lower += char(c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c);
    if (lower == "zh" || lower == "zh-cn" || lower == "zh_cn" || lower == "zh_hans") lower = "zh-hans";
    if (lower == "zh-tw" || lower == "zh_tw" || lower == "zh_hant") lower = "zh-hant";
    if (lower == "pt-br" || lower == "pt_br") lower = "pt";
    for (size_t i = 0; i < size_t(Lang::count); ++i)
        if (lower == kCodes[i]) return int(i);
    return -1;
}

// The game's language from its own word for "Legendary" (the rarity), as Find and Embervale Teleport tell it.
// False when the text is empty or unknown; the caller keeps its previous language then.
inline bool Detect(std::string_view legendary, Lang& out) {
    auto has = [&](const char* part) { return legendary.find(part) != std::string_view::npos; };
    auto starts = [&](const char* prefix) {
        size_t n = strlen(prefix);
        if (legendary.size() < n) return false;
        for (size_t i = 0; i < n; ++i) {
            char a = legendary[i];
            if (a >= 'A' && a <= 'Z') a = char(a - 'A' + 'a');
            if (a != prefix[i]) return false;
        }
        return true;
    };
    if (legendary.empty()) return false;
    if (starts("legendary")) out = Lang::en;
    else if (starts("legendär") || starts("legendÄr")) out = Lang::de;
    else if (starts("légend") || starts("lÉgend")) out = Lang::fr;
    else if (starts("legendari")) out = Lang::es;
    else if (starts("leggend")) out = Lang::it;
    else if (starts("legendá") || starts("legendÁ") || starts("lend")) out = Lang::pt;
    else if (starts("legendarn")) out = Lang::pl;
    else if (starts("efsane")) out = Lang::tr;
    else if (has("Леген") || has("ЛЕГЕН") || has("леген")) {
        // Russian or Ukrainian: the letters only Ukrainian has, else its endings (-ний, -на, -не).
        auto ends = [&](const char* suffix) {
            size_t n = strlen(suffix);
            return legendary.size() >= n && legendary.substr(legendary.size() - n) == suffix;
        };
        bool uk = has("і") || has("І") || has("ї") || has("Ї") || has("є") || has("Є") || has("ґ") || has("Ґ") || ends("ний") ||
                  ends("на") || ends("не") || ends("НИЙ") || ends("НА") || ends("НЕ");
        out = uk && !has("ы") && !has("Ы") ? Lang::uk : Lang::ru;
    } else if (has("전설")) out = Lang::ko;
    else if (has("レジェ") || has("伝説")) out = Lang::ja;
    else if (has("传") || has("说")) out = Lang::zhHans;
    else if (has("傳") || has("說")) out = Lang::zhHant;
    else if (legendary.size() >= 3 && uint8_t(legendary[0]) == 0xE0 && (uint8_t(legendary[1]) == 0xB8 || uint8_t(legendary[1]) == 0xB9))
        out = Lang::th;
    else return false;
    return true;
}

} // namespace deshrouded::text
