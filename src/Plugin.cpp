#include <F4SE/Impl/PCH.h>
#include <F4SE/API.h>
#include <F4SE/Interfaces.h>
#include <F4SE/Version.h>
#include <RE/T/TESFile.h>
#include <RE/T/TESDataHandler.h>
#include <RE/T/TESObjectWEAP.h>
#include <RE/T/TESQuest.h>
#include <RE/T/TESLevItem.h>
#include <RE/B/BGSKeyword.h>
#include <RE/B/BGSComponent.h>
#include <RE/B/BGSPerk.h>
#include <RE/B/BSScript_Internal_VirtualMachine.h>
#include <RE/B/BSScript_IObjectHandlePolicy.h>
#include <RE/B/BSScriptUtil.h>
#include <RE/U/UI.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <fstream>
#include <format>
#include <map>
#include <set>
#include <thread>

namespace {
namespace VM = RE::BSScript;
using Weapon = RE::TESObjectWEAP;
using Script = RE::BSTSmartPointer<VM::Object>;
using Machine = VM::IVirtualMachine;
using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;
constexpr auto managerName = "Script_Z_CraftingManagerWeapons";
constexpr auto addonName = "Script_Z_CraftingAddon";
std::ofstream journal;
void logLine(const std::string& s) { journal << s << std::endl; }

struct Ref {
    const char* file{};
    uint32_t id{};
    template<class T> T* resolve() const {
        if (!id) return nullptr;
        auto* f = RE::TESDataHandler::GetSingleton()->LookupForm(id, file);
        if (!f || !f->Is(T::FORM_ID))
            throw std::runtime_error(std::format("missing or wrong form {}:{:06X}", file, id));
        return static_cast<T*>(f);
    }
};
struct Recipe {
    int category; Ref perk;
    Ref c1; int n1; Ref c2; int n2; Ref c3; int n3;
};
#include "Catalog.inc"

using Tags = std::set<std::string>;
void modifications(const RE::BGSMod::Container& item, Tags& tags,
                   std::set<const RE::BGSMod::Container*>& visiting) {
    namespace Mod = RE::BGSMod;
    if (!visiting.insert(&item).second) throw std::runtime_error("cyclic OMOD");
    for (auto& link : item.GetBuffer<Mod::Attachment::Instance>(0))
        if (link.mod && !link.optional) modifications(*link.mod, tags, visiting);
    for (auto& p : item.GetBuffer<Mod::Property::Mod>(1)) {
        if (p.target != uint32_t(Mod::Property::WEAPON::kKeywords) ||
            p.type != Mod::Property::TYPE::kForm || !p.data.form ||
            !p.data.form->Is(RE::BGSKeyword::FORM_ID)) continue;
        auto name = static_cast<RE::BGSKeyword*>(p.data.form)->formEditorID.c_str();
        if (p.op == Mod::Property::OP::kAdd) tags.insert(name);
        if (p.op == Mod::Property::OP::kRem) tags.erase(name);
    }
    visiting.erase(&item);
}

std::string match(const Tags& h) {
    auto tag = [&](std::string_view n) { return h.contains(std::string(n)); };
    auto type = [&](std::string_view n) { return tag("WeaponType" + std::string(n)); };
    auto part = [&](std::string_view n) { return tag("ma_Z_WeaponParts_" + std::string(n)); };
    auto contains = [&](std::string_view n) {
        return std::ranges::any_of(h, [&](auto& s) {return s.find(n) != s.npos;});
    };
    if (type("_Companion") || type("Thrown") || type("Mine") || type("GrenadeItem") ||
        type("Grenade") || type("SettlerT1") || type("SettlerT2") || tag("ma_Binoculars"))
        return "!special";
    if (type("FlareGun") && !type("MissileLauncher")) return "Combat Pistol";
    if (type("Syringer")) return "Combat Rifle";
    if (tag("AnimsAcidSoaker")) return "Combat Pistol";
    if (contains("TeslaCannon")) return "Tesla Cannon";
    if (type("Flamer") || type("Cryolater") || part("CryoGun") || tag("ma_P94")) return "Winchester P94";
    if (type("Fatman") || type("MissileLauncher") || type("RailwayRifle") ||
        type("Broadsider") || type("JunkJet") || contains("AmmoSet_40mm") ||
        contains("GrenadeLauncher")) return "Shoulder Mounted MG";
    if (tag("00SMMGSpadeyAnims") || tag("ma_00SMMG_Barrels")) return "Shoulder Mounted Machine Gun";
    if (tag("ma_LAERStunStick")) return "Tesla Baton";
    if (tag("ma_makeshiftLaser") || tag("ma_LaserGunCrude")) return "Crude Laser Shotgun";
    if (tag("ma_M72Gauss")) return "M72 Gauss Rifle";
    if (tag("ma_RPD_ChainSaw")) return "R5A Minigun";
    if (tag("ma_Lewisgun")) return "Lewis Gun";
    if (contains("ma_HuntingRevolver")) return "Hunting Revolver";
    if (tag("AnimsGaussRevolver")) return "Charger";
    if (tag("ma_G86") && type("Plasma")) return "Glock 86";
    if (type("GaussRifleVICE") && type("Energy")) return "VICE Gauss Rifle";
    if (tag("AnimsLeverAction")) return type("Shotgun") ? "Lever Action Shotgun" : "Lever Action Rifle";
    if (tag("ma_IndustrialGauntlet")) return "Industrial Gauntlet";
    if (tag("ma_GL_AmmoSet_LaserGarand")) return "Laser Garand";
    if (tag("ma_GL_AmmoSet_PlasmaJezail")) return "Plasma Jezail";
    if (tag("ma_G11_Laser") && type("Laser")) return "G11 Space Magic";
    if (tag("ma_DeathclawGauntlet")) return "Deathclaw Gauntlet";
    if (type("Shishkebab") || type("HABladeSuper")) return "Shishkebab";
    if (tag("ma_PoolCue")) return type("Melee2H") ? "Sledgehammer" : "Tire Iron";
    if (contains("SpearModAssociation")) return "Spear";
    if (contains("Bayonet") && type("Melee1H")) return "Combat Knife";
    if (tag("ma_MicroSledge")) return "Micro Sledge";
    if (tag("ma_BoardMachineMace")) return "Improvised Mace";
    if (tag("ma_BoardSynthBlade")) return "Synth Blade";
    if (tag("ma_Sledgehammer") && type("Melee2H")) return "Sledgehammer";
    if (tag("AnimsBaton") && type("Melee1H")) return "Baton";
    if (tag("ma_BaseballBat")) return "Aluminum Bat";
    if (tag("ma_Weapon_Board") || tag("ma_Board")) return "Improvised War Club";
    if (type("Ripper")) return "Ripper";
    if (type("Bladed")) return type("Melee1H") ? "Machete" : "Handmade Axe";
    bool tech = part("MeleeTech") || part("MeleeFueled");
    if (type("Unarmed") || type("HandToHand")) return tech ? "Power Fist" : "Knuckles";
    if (type("Blunt") || type("Melee1H") || type("Melee2H")) {
        if (tech) return type("Melee2H") ? "Super Sledge" : "Baton";
        return type("Melee2H") ? "Sledgehammer" : "Tire Iron";
    }
    if (type("GaussRifle")) return "Gauss Rifle";
    if (type("GatlingLaser")) return "Gatling Laser";
    if (type("LaserMusket")) return "Laser Musket";
    if (type("Minigun")) return "Minigun";
    bool bolt = contains("BoltAction");
    bool revolver = tag("ma_Z_AmmoSet_Pistol_357_Revolver");
    if (part("PipeRifle") || part("PipePistol"))
        return revolver ? "Pipe Revolver" : bolt ? "Pipe Bolt-Action" : "Pipe Gun";
    if (revolver) return "Revolver 44";
    if (type("Shotgun") && type("Laser")) return "Crude Laser Shotgun";
    if (contains("ma_DoubleBarrelShotgun")) return "Double-Barrel Shotgun";
    if (part("Shotgun") || type("Shotgun") || type("ShotgunCombat")) return "Combat Shotgun";
    if (part("Energy") || type("Laser") || type("Energy") || type("Plasma"))
        return type("Plasma") ? "Plasma Gun" : "Laser Gun";
    if (part("Heavy") || type("Explosive") || type("Fire")) return "Shoulder Mounted MG";
    if (part("Pistol")) return type("Rifle") && !type("Pistol") ? "Combat Rifle" : "Combat Pistol";
    if (type("LMG")) return "Light Machine Gun";
    if (type("SMG") || tag("ma_Z_AmmoSet_Rifle_38_SMG")) return "Submachine Gun";
    if (type("Pistol") && !part("Rifle")) return "Combat Pistol";
    if (part("Rifle") || type("Rifle") || type("AssaultRifle") || type("CombatRifle"))
        return bolt || (type("Sniper") && !type("Automatic")) ? "Hunting Rifle" : "Combat Rifle";
    if (type("HeavyGun")) return "Shoulder Mounted MG";
    return {};
}

std::string classify(Weapon* w, const std::string& key) {
    // V2 simulation assignments, including the mixed-tag cases.
    if (auto it=profiles.find(key); it!=profiles.end()) return it->second;
    Tags base;
    for (uint32_t i=0; i<w->numKeywords; ++i)
        if (auto* kw=w->keywords[i]) base.insert(kw->formEditorID.c_str());
    std::set<std::string> candidates;
    for (auto* item : w->objectTemplate.items) {
        if (!item) continue;
        auto tags=base;
        std::set<const RE::BGSMod::Container*> visiting;
        modifications(*item,tags,visiting);
        auto label=match(tags);
        if (item->isDefault && !label.empty()) return label;
        if (!label.empty()) candidates.insert(label);
    }
    if (candidates.size()==1) return *candidates.begin();
    if (candidates.size()>1) throw std::runtime_error("multiple recipes, no default template");
    return match(base);
}

Script bound(Machine& vm, RE::TESQuest* quest, const char* script) {
    auto handle=vm.GetObjectHandlePolicy().GetHandleForObject(uint32_t(RE::TESQuest::TYPE_ID),quest);
    Script obj;
    if (!vm.FindBoundObject(handle,script,false,obj,true)) return {};
    return obj;
}

// OG 1.10.163: use linked variable metadata, never assume PEX declaration order.
VM::Variable readVar(Machine& vm,const Script& obj,const char* name) {
    auto* t=obj->GetTypeInfo();
    auto* vars=t->GetVariableIter();
    auto base=t->GetTotalNumVariables()-t->GetNumVariables();
    for (uint32_t i=0; i<t->GetNumVariables(); ++i) {
        if (vars[i].name!=name) continue;
        VM::Variable result;
        if (!vm.GetVariableValue(obj,base+i,result))
            throw std::runtime_error(std::string("VM read failed: ")+name);
        return result;
    }
    throw std::runtime_error(std::string("VM variable missing: ")+name);
}

struct Table {
    std::map<Weapon*,std::string> items;
    size_t slots{}, free{}, missingAddons{};
};
void collect(Machine& vm,const Script& obj,const char* name,Table& table,bool external=false,
             RE::TESQuest* addonQuest=nullptr) {
    auto v=readVar(vm,obj,name);
    // An addon can expose a typed None instead of a populated NewWeapons
    // property. It has no entries to enumerate. Manager tables remain mandatory.
    if (addonQuest && (v.is<std::nullptr_t>() || (v.is<VM::Array>() && !VM::get<VM::Array>(v)))) {
        auto* file=addonQuest->GetFile(0);
        logLine(std::format("ERROR addon quest={:08X} source={} uninitialized: {} (no declarations; continuing)",
            addonQuest->GetFormID(),file ? file->GetFilename() : std::string_view{"<dynamic>"},name));
        ++table.missingAddons;
        return;
    }
    if (!v.is<VM::Array>()) throw std::runtime_error(std::string("not an array: ")+name);
    auto array=VM::get<VM::Array>(v);
    if (!array) throw std::runtime_error(std::string("uninitialized: ")+name);
    std::vector<RE::BSTSmartPointer<VM::Struct>> entries;
    {
        std::lock_guard guard(array->elementsLock);
        for (auto& elem:array->elements) {
            if (!elem.is<VM::Struct>()) continue;
            if (auto s=VM::get<VM::Struct>(elem)) entries.push_back(s);
        }
    }
    for (auto& s:entries) {
        VM::Variable weapon, label;
        {
            std::lock_guard guard(s->structLock);
            auto& index=s->type->varNameIndexMap;
            auto wi=index.find("WeaponItem"), li=index.find("Label");
            if (wi==index.end() || li==index.end()) throw std::runtime_error("WeaponStruct field mismatch");
            weapon=s->variables[wi->second];
            label=s->variables[li->second];
        }
        if (external) ++table.slots;
        auto ref=weapon.is<VM::Object>() ? VM::get<VM::Object>(weapon) : Script{};
        if (!ref) {
            if (external) ++table.free;
            continue;
        }
        auto* w=static_cast<Weapon*>(ref->Resolve(uint32_t(Weapon::TYPE_ID)));
        if (!w) {
            logLine(std::format("ERROR unresolved WeaponItem in {}, handle {:X}",name,ref->GetHandle()));
            continue;
        }
        std::string id=label.is<RE::BSFixedString>() ? VM::get<RE::BSFixedString>(label).c_str() : "";
        if (!external && id=="Unique Weapon Name ID") continue;
        table.items.emplace(w,id);
    }
}

struct Job {
    Weapon* w;
    std::string key, recipe;
};
std::vector<Job> queue;
size_t cursor{},added{},errors{};
std::string pending;
double elapsed{},sent{},due{};
bool scanned{};
std::atomic_uint epoch{};
std::atomic_bool running{},queued{};
std::atomic_int period{250};

void scan(Machine& vm,const Script& manager,const Table& live) {
    auto* dh=RE::TESDataHandler::GetSingleton();
    Table existing;
    collect(vm,manager,"::MainWeapons_var",existing);
    if (existing.items.empty()) throw std::runtime_error("empty ZX-1 main table");
    auto baseCount=existing.items.size();
    // Crafting addons may still be waiting for the loot manager. Reserve only
    // enabled crafting declarations, never the scrap or loot lists.
    for (auto* q:dh->GetFormArray<RE::TESQuest>()) {
        if (!q) continue;
        auto addon=bound(vm,q,addonName);
        if (!addon) continue;
        auto flag=readVar(vm,addon,"::CraftAddonEnabled_var");
        if (!flag.is<int>()) throw std::runtime_error("CraftAddonEnabled type mismatch");
        if (VM::get<int>(flag)>0) collect(vm,addon,"::NewWeapons_var",existing,false,q);
    }
    errors+=existing.missingAddons;
    logLine(std::format("addon scan: uninitialized={}",existing.missingAddons));
    size_t ignored=0;
    for (auto* w:dh->GetFormArray<Weapon>()) {
        if (!w || existing.items.contains(w) || live.items.contains(w) ||
            (w->GetFormFlags() & (4u|32u)) || (w->GetFormID()>>24)==0xff) continue;
        auto* origin=w->GetFile(0);
        if (!origin) {
            ++errors;
            logLine(std::format("ERROR no source plugin for {:08X}",w->GetFormID()));
            continue;
        }
        std::string file(origin->GetFilename());
        for (char& c:file) if (c>='A' && c<='Z') c+=32;
        auto local=w->GetFormID() & ((w->GetFormID()>>24)==0xfe?0xfff:0xffffff);
        auto key=std::format("{}:{:06X}",file,local);
        try {
            auto recipe=classify(w,key);
            if (recipe.starts_with('!')) { ++ignored; continue; }
            if (recipe.empty() || !recipes.contains(recipe)) throw std::runtime_error("no recipe: "+recipe);
            queue.push_back({w,key,recipe});
        } catch (const std::exception& e) {
            ++errors; logLine("ERROR "+key+" "+e.what());
        }
    }
    std::ranges::sort(queue,{},&Job::key);
    logLine(std::format("scan main={} declared={} external={} free={} special={} candidates={}",
        baseCount,existing.items.size(),live.items.size(),live.free,ignored,queue.size()));
    scanned=true;
}

bool dispatch(Machine& vm, const Script& obj, const Job& job, const std::string& id) {
    const auto& r=recipes.at(job.recipe);
    auto* perk=r.perk.resolve<RE::BGSPerk>();
    auto* c1=r.c1.resolve<RE::BGSComponent>();
    auto* c2=r.c2.resolve<RE::BGSComponent>();
    auto* c3=r.c3.resolve<RE::BGSComponent>();
    // Papyrus AddExternalWeapon: a direct weapon, no leveled-list replacement.
    return vm.DispatchMethodCall(obj->GetHandle(),managerName,"AddExternalWeapon",
        RE::BSTSmartPointer<VM::IStackCallbackFunctor>{}, RE::BSFixedString(id.c_str()),
        r.category,job.w,static_cast<RE::TESLevItem*>(nullptr),perk,
        c1,r.n1,c2,r.n2,c3,r.n3,2);
}

void finish() {
    running=false;
    logLine(std::format("end: registered={} errors={} remaining={}",added,errors,queue.size()-cursor));
}

void tick() {
    static auto last=Clock::now();
    static unsigned session=0;
    auto now=Clock::now();
    if (session!=epoch.load()) {
        session=epoch.load();
        last=now; elapsed=0; due=10; scanned=false; cursor=added=errors=0;
        pending.clear(); queue.clear(); period=250;
        logLine("new session: waiting for ZX-1 and manual addons");
    }
    auto dt=std::chrono::duration<double>(now-last).count(); last=now;
    auto* ui=RE::UI::GetSingleton();
    if (!ui || ui->GameIsPaused() || ui->GetMenuOpen("LoadingMenu") || ui->GetMenuOpen("MainMenu")) return;
    elapsed+=std::min(dt,0.5);
    if (elapsed<due) return;
    auto* vm=static_cast<Machine*>(VM::Internal::VirtualMachine::GetSingleton());
    if (!vm) throw std::runtime_error("no Papyrus VM");
    auto* quest=Ref{"Z_Horizon.esp",0x12271C}.resolve<RE::TESQuest>();
    auto manager=bound(*vm,quest,managerName);
    bool ready=false;
    if (manager && manager->IsInitialized()) {
        const auto flag=readVar(*vm,manager,"ExternalImportReady");
        if (!flag.is<bool>()) throw std::runtime_error("ExternalImportReady type mismatch");
        ready=VM::get<bool>(flag);
    }
    if (!ready) {
        if (elapsed>90) throw std::runtime_error("manager not ready after 90s");
        return;
    }
    Table live;
    for (auto name:{"ExternalWeapons1","ExternalWeapons2","ExternalWeapons3"})
        collect(*vm,manager,name,live,true);
    if (live.slots!=360) throw std::runtime_error("ZX-1 expansion arrays not initialized: "+std::to_string(live.slots));
    if (!scanned) {scan(*vm,manager,live); period=35;}
    if (!pending.empty()) {
        auto& job=queue[cursor];
        auto it=live.items.find(job.w);
        if (it==live.items.end() || it->second!=pending) {
            if (elapsed-sent<15) return;
            throw std::runtime_error("AddExternalWeapon not confirmed: "+job.key+" "+job.recipe);
        }
        ++added; ++cursor;
        logLine("registered "+pending+" "+job.recipe);
        pending.clear();
    }
    while (cursor<queue.size()) {
        auto& job=queue[cursor];
        if (live.items.contains(job.w)) { ++cursor; continue; }
        if (!live.free) {
            logLine("ERROR ZX-1 full, first unregistered "+job.key);
            ++errors; finish(); return;
        }
        auto id="ZX1Auto/"+job.key;
        try {
            if (dispatch(*vm,manager,job,id)) {pending=id; sent=elapsed; return;}
            throw std::runtime_error("VM rejected AddExternalWeapon");
        } catch (const std::exception& e) {
            ++errors; logLine("ERROR "+job.key+" "+e.what()); ++cursor;
        }
    }
    finish();
}

// F4SE 0.6.23 has AddTask but no permanent task. The worker only schedules;
// all form lookups, Papyrus calls and state transitions run on the game thread.
void worker() {
    for (;;) {
        running.wait(false);
        std::this_thread::sleep_for(std::chrono::milliseconds(period.load()));
        if (!running || queued.exchange(true)) continue;
        F4SE::GetTaskInterface()->AddTask([] {
            try { if (running) tick(); }
            catch (const std::exception& e) {
                ++errors; logLine(std::string("ERROR ")+e.what()); finish();
            }
            queued=false;
        });
    }
}
void message(F4SE::MessagingInterface::Message* m) {
    using M=F4SE::MessagingInterface;
    if (m->type==M::kPreLoadGame) { running=false; ++epoch; }
    if (m->type==M::kNewGame || (m->type==M::kPostLoadGame && m->data)) {
        ++epoch; running=true;
        running.notify_one();
    }
}
}

extern "C" __declspec(dllexport) bool F4SEPlugin_Query(const F4SE::QueryInterface* api,F4SE::PluginInfo* info) {
    *info={F4SE::PluginInfo::kVersion,"ZX1AutoCraft",2};
    return !api->IsEditor() && api->RuntimeVersion()==F4SE::RUNTIME_1_10_163;
}
extern "C" __declspec(dllexport) bool F4SEPlugin_Load(const F4SE::LoadInterface* api) {
    if (api->IsEditor() || api->RuntimeVersion()!=F4SE::RUNTIME_1_10_163) return false;
    F4SE::Init(api,F4SE::InitInfo{.log=false,.hook=false});
    journal.open("Data/F4SE/Plugins/ZX1AutoCraft.log",std::ios::app);
    if (!journal) return false;
    logLine("ZX1AutoCraft 0.1.1 / Fallout 4 1.10.163");
    if (!F4SE::GetTaskInterface() || !F4SE::GetMessagingInterface() ||
        !F4SE::GetMessagingInterface()->RegisterListener(message)) {
        logLine("ERROR no F4SE tasks or messaging"); return false;
    }
    std::thread(worker).detach();
    return true;
}
