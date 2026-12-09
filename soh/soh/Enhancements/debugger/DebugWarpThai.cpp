#include "DebugWarpThai.h"

#include <unordered_map>

namespace {

// Place and room names. Spelling follows the rest of the Thai UI (ThaiTable.inc).
const std::unordered_map<std::string, const char*>& Names() {
    static const std::unordered_map<std::string, const char*> names = {
        // ---- scenes ----
        { "Hyrule Field", "ทุ่งไฮรูล" },
        { "Kokiri Forest", "ป่าโคคิริ" },
        { "Kokiri Buildings", "อาคารในป่าโคคิริ" },
        { "Lost Woods", "ป่าลึกลับ" },
        { "Sacred Forest Meadow", "ทุ่งป่าศักดิ์สิทธิ์" },
        { "Castle Town Entrance", "ทางเข้าเมืองปราสาท" },
        { "Market", "ตลาด" },
        { "Castle Town Alley", "ตรอกเมืองปราสาท" },
        { "Castle Town Buildings", "อาคารในเมืองปราสาท" },
        { "Temple of Time", "วิหารแห่งกาลเวลา" },
        { "Hyrule Castle", "ปราสาทไฮรูล" },
        { "Hyrule Castle Courtyard", "ลานปราสาทไฮรูล" },
        { "Lon Lon Ranch", "ฟาร์มลอนลอน" },
        { "Lon Lon Ranch Buildings", "อาคารในฟาร์มลอนลอน" },
        { "Kakariko Village", "หมู่บ้านคาคาริโกะ" },
        { "Kakariko Buildings", "อาคารในคาคาริโกะ" },
        { "Graveyard", "สุสาน" },
        { "Graves", "หลุมศพ" },
        { "Death Mountain Trail", "เส้นทางภูเขาเดธ" },
        { "Goron City", "เมืองโกรอน" },
        { "Death Mountain Crater", "ปล่องภูเขาเดธ" },
        { "Zora River", "แม่น้ำโซรา" },
        { "Zoras Domain", "อาณาจักรโซรา" },
        { "Zoras Fountain", "น้ำพุโซรา" },
        { "Lake Hylia", "ทะเลสาบไฮเลีย" },
        { "Lake Hylia Buildings", "อาคารริมทะเลสาบไฮเลีย" },
        { "Gerudo Valley", "หุบเขาเกอรูโด" },
        { "Gerudo Fortress", "ป้อมเกอรูโด" },
        { "Thieves Hideout", "ที่ซ่อนโจร" },
        { "Haunted Wasteland", "ทะเลทรายผีสิง" },
        { "Desert Colossus", "ยักษ์ทะเลทราย" },
        { "Deku Tree", "ต้นไม้เดคู" },
        { "Dodongos Cavern", "ถ้ำโดดองโก" },
        { "Jabu Jabu", "ท้องจาบูจาบู" },
        { "Forest Temple", "วิหารป่า" },
        { "Fire Temple", "วิหารไฟ" },
        { "Water Temple", "วิหารน้ำ" },
        { "Shadow Temple", "วิหารเงา" },
        { "Spirit Temple", "วิหารวิญญาณ" },
        { "Ganons Castle", "ปราสาทกานอน" },
        { "Bottom of the Well", "ก้นบ่อน้ำ" },
        { "Ice Cavern", "ถ้ำน้ำแข็ง" },
        { "Gerudo Training Ground", "สนามฝึกเกอรูโด" },
        { "Warps", "วาร์ปเพลง" },
        { "Shops", "ร้านค้า" },
        { "Great Fairies", "นางฟ้าผู้ยิ่งใหญ่" },
        { "Chest Grottos", "ถ้ำหีบสมบัติ" },
        { "Scrub Grottos", "ถ้ำเดคูสครับ" },
        { "Other Grottos", "ถ้ำอื่น ๆ" },
        { "Debug (Use with caution)", "ดีบัก (ใช้อย่างระมัดระวัง)" },

        // ---- places used by "From ..." and entrance names ----
        { "Alley House", "บ้านในซอย" },
        { "Back Alley", "ตรอกหลัง" },
        { "Back Tower", "หอคอยหลัง" },
        { "Tower", "หอคอย" },
        { "Barinade's Lair", "ห้องบอสบารินาเด" },
        { "Bazaar", "ร้านบาซาร์" },
        { "Bazaar Shop", "ร้านบาซาร์" },
        { "Before Phantom Ganon", "ก่อนถึงแฟนทอมกานอน" },
        { "Before Twinrova", "ก่อนถึงทวินโรวา" },
        { "Before Volvagia", "ก่อนถึงโวลวาเจีย" },
        { "Bolero of Fire Warp", "วาร์ปเพลงโบเลโรแห่งไฟ" },
        { "Bombchu Bowling Minigame", "มินิเกมโบว์ลิงบอมบ์จู" },
        { "Bomchu Bowling Minigame", "มินิเกมโบว์ลิงบอมบ์จู" },
        { "Bombchu Shop", "ร้านบอมบ์จู" },
        { "Bongo Bongo's Lair", "ห้องบอสบองโกบองโก" },
        { "Outside Bongo Bongo", "นอกห้องบองโกบองโก" },
        { "Boss House", "บ้านบอส" },
        { "Bottom of Well", "ก้นบ่อน้ำ" },
        { "Bridge", "สะพาน" },
        { "Carpenter's Tent", "เต็นท์ช่างไม้" },
        { "Carpenter's Tent/ Running Man Minigame", "เต็นท์ช่างไม้ / มินิเกมนักวิ่ง" },
        { "Castle", "ปราสาท" },
        { "Castle Courtyard", "ลานปราสาท" },
        { "Courtyard Guard Capture", "ฉากถูกทหารยามจับที่ลานปราสาท" },
        { "Crawlspace", "ช่องคลาน" },
        { "Crushing Room", "ห้องบดขยี้" },
        { "Dampes Grave", "หลุมศพแดมเป้" },
        { "Dampes Grave Minigame", "มินิเกมหลุมศพแดมเป้" },
        { "Inside Dampe's Hut", "ในกระท่อมแดมเป้" },
        { "Dark Link Room", "ห้องดาร์กลิงก์" },
        { "Death Mountain", "ภูเขาเดธ" },
        { "Depth Test", "แมพทดสอบความลึก" },
        { "Dog House", "บ้านสุนัข" },
        { "Drawbridge", "สะพานชัก" },
        { "Near Drawbridge", "ใกล้สะพานชัก" },
        { "Entrance", "ทางเข้า" },
        { "Epona Song Cutscene", "คัตซีนเพลงเอโปนา" },
        { "Fairy Fountain", "น้ำพุนางฟ้า" },
        { "Fishing Pond", "บ่อตกปลา" },
        { "Fishing Pond Minigame", "มินิเกมบ่อตกปลา" },
        { "Ganon Death Cutscene", "คัตซีนกานอนพ่ายแพ้" },
        { "Ganon's Lair", "ห้องบอสกานอน" },
        { "Ganondorf Defeated", "เอาชนะกานอนดอร์ฟแล้ว" },
        { "Ganondorf's Lair", "ห้องกานอนดอร์ฟ" },
        { "Gerudo Fortress Jail", "คุกป้อมเกอรูโด" },
        { "Gohma's Lair", "ห้องบอสโกห์มา" },
        { "Goron City Shop", "ร้านในเมืองโกรอน" },
        { "Grannys Potion Shop", "ร้านยาของคุณยาย" },
        { "Gravekeepers Hut", "กระท่อมคนเฝ้าสุสาน" },
        { "Great Fairy", "นางฟ้าผู้ยิ่งใหญ่" },
        { "Happy Mask Shop", "ร้านหน้ากากแฮปปี้" },
        { "Horseback Riding Minigame", "มินิเกมขี่ม้า" },
        { "Hyrule Garden Game", "มินิเกมสวนไฮรูล" },
        { "Impas House", "บ้านอิมปา" },
        { "King Dodongo", "ราชาโดดองโก" },
        { "King Dodongo's Lair", "ห้องบอสราชาโดดองโก" },
        { "Know-It-All Brothers House", "บ้านพี่น้องรู้ไปหมด" },
        { "Kokiri Shop", "ร้านโคคิริ" },
        { "Laboratory", "ห้องทดลอง" },
        { "Left Hand", "มือซ้าย" },
        { "Right Hand", "มือขวา" },
        { "Links Bed", "เตียงของลิงก์" },
        { "Links House", "บ้านของลิงก์" },
        { "Master Sword Pedestal", "แท่นดาบมาสเตอร์" },
        { "Midos House", "บ้านมิโด" },
        { "Minuet of Forest Warp", "วาร์ปเพลงมินูเอตแห่งป่า" },
        { "Morpha's Lair", "ห้องบอสมอร์ฟา" },
        { "Nabooru Fight", "ฉากต่อสู้นาบูรู" },
        { "Nocturne of Shadow Warp", "วาร์ปเพลงน็อกเทิร์นแห่งเงา" },
        { "Outside", "ด้านนอก" },
        { "Outside Temple of Time", "นอกวิหารแห่งกาลเวลา" },
        { "Owl Drop Spot from Death Mountain", "จุดที่นกฮูกปล่อยลงจากภูเขาเดธ" },
        { "Phantom Ganon's Lair", "ห้องแฟนทอมกานอน" },
        { "Pot House", "บ้านหม้อ" },
        { "Potion Shop", "ร้านขายยา" },
        { "Prelude of Light Warp", "วาร์ปเพลงพรีลูดแห่งแสง" },
        { "Ranch House", "บ้านในฟาร์ม" },
        { "ReDead Grave", "หลุมศพรีเดด" },
        { "Redead Grave", "หลุมศพรีเดด" },
        { "Requiem of Spirit Warp", "วาร์ปเพลงเรเควียมแห่งวิญญาณ" },
        { "Royal Familys Tomb", "สุสานราชวงศ์" },
        { "Suns Song Cutscene", "คัตซีนเพลงสุริยา" },
        { "SRD Map", "แมพ SRD" },
        { "Sacred Meadow", "ทุ่งศักดิ์สิทธิ์" },
        { "Sarias House", "บ้านซาเรีย" },
        { "Serenade Of Water Warp", "วาร์ปเพลงเซเรเนดแห่งน้ำ" },
        { "Shield Grave", "หลุมศพโล่" },
        { "Shooting Gallery", "ลานยิงเป้า" },
        { "Shooting Gallery Duplicate", "ลานยิงเป้า (ซ้ำ)" },
        { "Shooting Gallery Minigame", "มินิเกมลานยิงเป้า" },
        { "Skulltula House", "บ้านสกัลทูลา" },
        { "Stables", "คอกม้า" },
        { "Stairs to Lair", "บันไดไปห้องบอส" },
        { "Stalfos Boss Room", "ห้องบอสสตัลฟอส" },
        { "Stalfos Miniboss Room", "ห้องมินิบอสสตัลฟอส" },
        { "Test Map", "แมพทดสอบ" },
        { "Test Room", "ห้องทดสอบ" },
        { "Thrown out of Fortress", "ถูกโยนออกจากป้อม" },
        { "Treasure Box Minigame", "มินิเกมกล่องสมบัติ" },
        { "Treasure Chest Grave", "หลุมศพหีบสมบัติ" },
        { "Treasure Chest Warp", "วาร์ปหีบสมบัติ" },
        { "Twinrova's Lair", "ห้องบอสทวินโรวา" },
        { "Twins House", "บ้านฝาแฝด" },
        { "Volvagia's Lair", "ห้องบอสโวลวาเจีย" },
        { "Windmill", "กังหันลม" },
        { "Zelda", "เซลดา" },
        { "Zeldas Courtyard", "ลานของเซลดา" },
        { "Zora Shop", "ร้านโซรา" },
        { "Kakariko", "คาคาริโกะ" },
    };
    return names;
}

// Text inside "( )" at the end of a name.
const std::unordered_map<std::string, const char*>& Suffixes() {
    static const std::unordered_map<std::string, const char*> suffixes = {
        { "Left", "ซ้าย" },
        { "Right", "ขวา" },
        { "Market", "ตลาด" },
        { "Kakariko", "คาคาริโกะ" },
        { "Adult", "ผู้ใหญ่" },
        { "Child", "เด็ก" },
        { "Cow", "วัว" },
        { "Near Cow", "ใกล้วัว" },
        { "Back Entrance", "ทางเข้าด้านหลัง" },
        { "Left Hand", "มือซ้าย" },
        { "Right Hand", "มือขวา" },
        { "Broken", "พัง" },
    };
    return suffixes;
}

bool StartsWith(const std::string& s, const char* prefix) {
    return s.rfind(prefix, 0) == 0;
}

std::string Trim(const std::string& s) {
    size_t a = s.find_first_not_of(' ');
    if (a == std::string::npos) {
        return "";
    }
    size_t b = s.find_last_not_of(' ');
    return s.substr(a, b - a + 1);
}

std::string Entrance(const std::string& en);

// Translates one name, with an optional "(suffix)" and ", " / " - " joined parts.
std::string Place(const std::string& en) {
    // "Outside Temple of Time - From Market": every part on its own
    size_t dash = en.find(" - ");
    if (dash != std::string::npos) {
        return Entrance(en.substr(0, dash)) + " - " + Entrance(en.substr(dash + 3));
    }
    size_t comma = en.find(", ");
    if (comma != std::string::npos) {
        return Entrance(en.substr(0, comma)) + " " + Entrance(en.substr(comma + 2));
    }

    auto found = Names().find(en);
    if (found != Names().end()) {
        return found->second;
    }

    // "Gerudo Fortress (3)", "Potion Shop (Market)", ...
    size_t open = en.rfind(" (");
    if (open != std::string::npos && !en.empty() && en.back() == ')') {
        std::string base = en.substr(0, open);
        std::string inside = en.substr(open + 2, en.size() - open - 3);
        auto suffix = Suffixes().find(inside);
        std::string insideTh = suffix != Suffixes().end() ? suffix->second : inside; // numbers stay as they are
        return Place(base) + " (" + insideTh + ")";
    }
    return en;
}

std::string Entrance(const std::string& en) {
    if (StartsWith(en, "From ")) {
        return std::string("จาก") + Place(en.substr(5));
    }
    return Place(en);
}

} // namespace

std::string DebugWarpThai_Scene(const std::string& english) {
    std::string s = Trim(english);
    std::string number;
    size_t colon = s.find(':');
    if (colon != std::string::npos && colon <= 3) {
        number = s.substr(0, colon + 1);
        s = s.substr(colon + 1);
    }
    return number + Place(s);
}

std::string DebugWarpThai_Entrance(const std::string& english) {
    return Entrance(Trim(english));
}
