// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vixen420
//
// What Nest Down does with each kind of selection, checked without Illustrator.
// tests\nest-down.ps1 builds and runs this.
//
// The plugin's own source is compiled in below and runs against a stand-in for
// the art tree, so a pass says which route the command takes. It says nothing
// about what Illustrator's own Group then does.
//
// Additional permission under GPL-3.0 section 7: this file may be combined with
// the Adobe Illustrator SDK. See LICENSE-EXCEPTION.

#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "IllustratorSDK.h"
#include "SubgroupSuites.h"
#include "SDKAboutPluginsHelper.h"

/* The commands are private to the plugin class. */
#define private public
#define protected public
#include "../../plugin/Source/SubgroupPlugin.cpp"
#undef protected
#undef private

/* The SDK declares this type and never says what is in it. */
struct ArtObject
{
    std::string name;
    short       type;
    ai::int32   attr;
    bool        layer;
    ArtObject*  parent;
    std::vector<ArtObject*> kids;
};

static std::vector<ArtObject*> gAll;
static const AICommandID        kGroupId = 7;
static int                     gNativeGroups = 0;
static bool                    gTyping = false;
static bool                    gKnowsGroup = true;
static ASErr                   gNativeResult = kNoErr;
static bool                    gEnabled = false;

static ArtObject* Add(const char* name, short type, ArtObject* parent, bool layer = false)
{
    ArtObject* a = new ArtObject{ name, type, 0, layer, parent, {} };
    if (parent) parent->kids.push_back(a);
    gAll.push_back(a);
    return a;
}

/* A container is selected when anything in it is, and fully selected when
   everything in it is, as AIArt.h describes. */
static void Settle(ArtObject* a)
{
    if (a->kids.empty()) return;
    bool any = false, every = true;
    for (ArtObject* k : a->kids) {
        Settle(k);
        any   = any   || (k->attr & kArtSelected) != 0;
        every = every && (k->attr & kArtFullySelected) != 0;
    }
    a->attr = (any ? kArtSelected : 0) | (every ? kArtFullySelected : 0);
}

static void PickWhole(ArtObject* a)
{
    a->attr = kArtSelected | kArtFullySelected;
    for (ArtObject* k : a->kids) PickWhole(k);
}

/* As AIArt.h describes a path with only some segments selected. Illustrator 2026
   and 2027 report such a path the way PickWhole leaves it, at least when a script
   selects the segments. */
static void PickPart(ArtObject* a) { a->attr = kArtSelected; }

/* ------------------------------------------------- the suites it needs -- */

static AIErr GetSelectedArt(AIArtHandle*** matches, ai::int32* count)
{
    std::vector<ArtObject*> found;
    for (ArtObject* a : gAll) if (a->attr & kArtSelected) found.push_back(a);
    AIArtHandle** handle = new AIArtHandle*;
    *handle = new AIArtHandle[found.size() + 1];
    std::copy(found.begin(), found.end(), *handle);
    *matches = handle;
    *count = (ai::int32) found.size();
    return kNoErr;
}

static AIErr GetArtType(AIArtHandle a, short* type) { *type = a->type; return kNoErr; }
static AIErr GetArtParent(AIArtHandle a, AIArtHandle* p) { *p = a->parent; return kNoErr; }
static AIErr IsArtLayerGroup(AIArtHandle a, ASBoolean* yes) { *yes = a->layer; return kNoErr; }

static AIErr GetArtUserAttr(AIArtHandle a, ai::int32 which, ai::int32* attr)
{
    *attr = a->attr & which;
    return kNoErr;
}

static AIErr SetArtUserAttr(AIArtHandle a, ai::int32 which, ai::int32 attr)
{
    a->attr = (a->attr & ~which) | (attr & which);
    return kNoErr;
}

static AIErr GetArtFirstChild(AIArtHandle a, AIArtHandle* child)
{
    *child = a->kids.empty() ? nullptr : a->kids.front();
    return kNoErr;
}

static AIErr GetArtSibling(AIArtHandle a, AIArtHandle* next)
{
    std::vector<ArtObject*>& row = a->parent->kids;
    auto at = std::find(row.begin(), row.end(), a) + 1;
    *next = at == row.end() ? nullptr : *at;
    return kNoErr;
}

static AIErr NewArt(short type, short order, AIArtHandle prep, AIArtHandle* made)
{
    ArtObject* parent = order == kPlaceAbove ? prep->parent : prep;
    ArtObject* a = new ArtObject{ "new", type, 0, false, parent, {} };
    std::vector<ArtObject*>& row = parent->kids;
    row.insert(order == kPlaceAbove ? std::find(row.begin(), row.end(), prep) : row.begin(), a);
    gAll.push_back(a);
    *made = a;
    return kNoErr;
}

static AIErr ReorderArt(AIArtHandle a, short, AIArtHandle prep)
{
    std::vector<ArtObject*>& row = a->parent->kids;
    row.erase(std::find(row.begin(), row.end(), a));
    a->parent = prep;
    prep->kids.push_back(a);
    return kNoErr;
}

static AIErr DisposeHandle(AIMdMemoryHandle h)
{
    AIArtHandle** handle = reinterpret_cast<AIArtHandle**>(h);
    delete[] *handle;
    delete handle;
    return kNoErr;
}

static AIErr GetBooleanPreference(const char*, const char*, AIBoolean* value)
{
    *value = false;
    return kNoErr;
}

static AIErr EnableItem(AIMenuItemHandle)  { gEnabled = true;  return kNoErr; }
static AIErr DisableItem(AIMenuItemHandle) { gEnabled = false; return kNoErr; }

static AIErr GetCommandIDFromName(const char* name, AICommandID* id)
{
    if (!gKnowsGroup || strcmp(name, "group") != 0) return kBadParameterErr;
    *id = kGroupId;
    return kNoErr;
}

static AIErr InvokeMenuAction(AICommandID id)
{
    if (id == kGroupId) ++gNativeGroups;
    return gNativeResult;
}

static AIErr HasTextFocus(AIBoolean* focus) { *focus = gTyping; return kNoErr; }

/* --------------------------------------------------------------- cases -- */

static std::string Tree(const ArtObject* a)
{
    if (a->kids.empty()) return a->name;
    std::string s = a->name + "(";
    for (size_t i = 0; i < a->kids.size(); ++i) s += (i ? " " : "") + Tree(a->kids[i]);
    return s + ")";
}

struct Drawing
{
    ArtObject *one, *two, *a, *b, *c, *g, *d, *e, *compound, *hole, *rim, *h, *f;
    Drawing()
    {
        gAll.clear();
        gNativeGroups = 0;
        one = Add("one", kGroupArt, nullptr, true);
        a = Add("a", kPathArt, one);
        b = Add("b", kPathArt, one);
        g = Add("g", kGroupArt, one);
        d = Add("d", kPathArt, g);
        e = Add("e", kPathArt, g);
        compound = Add("compound", kCompoundPathArt, one);
        hole = Add("hole", kPathArt, compound);
        rim = Add("rim", kPathArt, compound);
        two = Add("two", kGroupArt, nullptr, true);
        c = Add("c", kPathArt, two);
        h = Add("h", kGroupArt, two);
        f = Add("f", kPathArt, h);
        Add("i", kPathArt, h);
    }
    void Ready() { Settle(one); Settle(two); }
};

static int gFailed = 0, gRun = 0;

static void Expect(const char* what, const std::string& got, const std::string& wanted)
{
    ++gRun;
    if (got == wanted) { printf("ok    %s\n", what); return; }
    ++gFailed;
    printf("FAIL  %s\n        got    %s\n        wanted %s\n", what, got.c_str(), wanted.c_str());
}

int main()
{
    static AIArtSuite           art = {};
    static AIMatchingArtSuite   matching = {};
    static AIMdMemorySuite      memory = {};
    static AIPreferenceSuite    preference = {};
    static AIMenuSuite          menu = {};
    static AICommandManagerSuite command = {};
    static AIDocumentSuite      document = {};
    art.GetArtType = GetArtType;
    art.GetArtParent = GetArtParent;
    art.IsArtLayerGroup = IsArtLayerGroup;
    art.GetArtUserAttr = GetArtUserAttr;
    art.SetArtUserAttr = SetArtUserAttr;
    art.GetArtFirstChild = GetArtFirstChild;
    art.GetArtSibling = GetArtSibling;
    art.NewArt = NewArt;
    art.ReorderArt = ReorderArt;
    matching.GetSelectedArt = GetSelectedArt;
    memory.MdMemoryDisposeHandle = DisposeHandle;
    preference.GetBooleanPreference = GetBooleanPreference;
    menu.EnableItem = EnableItem;
    menu.DisableItem = DisableItem;
    menu.InvokeMenuAction = InvokeMenuAction;
    command.GetCommandIDFromName = GetCommandIDFromName;
    document.HasTextFocus = HasTextFocus;
    sAIArt = &art;
    sAIMatchingArt = &matching;
    sAIMdMemory = &memory;
    sAIPreference = &preference;
    sAIMenu = &menu;
    sAICommandManager = &command;
    sAIDocument = &document;

    SubgroupPlugin plugin(nullptr);
    plugin.fGroupCmdMenu = reinterpret_cast<AIMenuItemHandle>(1);
    plugin.fWrapMenu     = reinterpret_cast<AIMenuItemHandle>(2);

    /* What the command does, as "native" or as the first layer afterward, and
       whether the menu offers it. */
    auto down = [&](Drawing& x) {
        x.Ready();
        AIMenuMessage message = {};
        message.menuItem = plugin.fGroupCmdMenu;
        plugin.UpdateMenuItem(&message);
        const ASErr err = plugin.DoGroup();
        std::string s = gEnabled ? "on, " : "off, ";
        if (err) s += "error, ";
        if (gNativeGroups > 1) s += "more than once, ";
        return s + (gNativeGroups ? "native" : Tree(x.one));
    };
    const std::string same = "one(a b g(d e) compound(hole rim))";

    { Drawing x; Expect("nothing selected", down(x), "off, " + same); }
    { Drawing x; PickWhole(x.a); PickWhole(x.b);
      Expect("two paths of one layer", down(x), "on, one(new(a b) g(d e) compound(hole rim))"); }
    { Drawing x; PickWhole(x.d);
      Expect("one path of a group", down(x), "on, one(a b g(new(d) e) compound(hole rim))"); }
    { Drawing x; PickWhole(x.g);
      Expect("a whole group", down(x), "on, one(a b g(new(d e)) compound(hole rim))"); }

    { Drawing x; PickWhole(x.a); PickWhole(x.c); Expect("paths of two layers", down(x), "on, native"); }
    { Drawing x; PickWhole(x.a); PickWhole(x.d); Expect("a loose path and a path of a group", down(x), "on, native"); }
    { Drawing x; PickWhole(x.d); PickWhole(x.f); Expect("paths of two groups", down(x), "on, native"); }
    { Drawing x; PickPart(x.a); Expect("part of one path", down(x), "on, native"); }
    { Drawing x; PickPart(x.a); PickPart(x.b); Expect("parts of two paths", down(x), "on, native"); }
    { Drawing x; PickWhole(x.a); PickPart(x.b); Expect("a path and part of another", down(x), "on, native"); }
    { Drawing x; PickWhole(x.g); PickPart(x.a); Expect("a whole group and part of a path", down(x), "on, native"); }
    { Drawing x; PickWhole(x.hole); Expect("one path of a compound path", down(x), "on, native"); }

    { Drawing x; PickPart(x.a); gNativeResult = kBadParameterErr;
      Expect("a refusal by Illustrator adds no error", down(x), "on, native"); gNativeResult = kNoErr; }
    { Drawing x; PickPart(x.a); sAICommandManager = nullptr;
      Expect("without the command suite nothing happens", down(x), "on, " + same); sAICommandManager = &command; }
    { Drawing x; PickPart(x.a); gKnowsGroup = false;
      Expect("without a Group command nothing happens", down(x), "on, " + same); gKnowsGroup = true; }

    { Drawing x; PickPart(x.a); gTyping = true;
      Expect("part of an object while text is edited", down(x), "off, " + same); gTyping = false; }
    { Drawing x; PickWhole(x.a); gTyping = true;
      Expect("a whole object while text is edited", down(x), "off, " + same); gTyping = false; }
    { Drawing x; PickPart(x.a); sAIDocument = nullptr;
      Expect("without the document suite it groups as usual", down(x), "on, native"); sAIDocument = &document; }

    { Drawing x; PickPart(x.a); x.Ready();
      AIMenuMessage message = {};
      message.menuItem = plugin.fWrapMenu;
      plugin.UpdateMenuItem(&message);
      plugin.DoWrap();
      Expect("Nest Up still leaves out part of a path",
             (gEnabled ? "on, " : "off, ") + Tree(x.one) + (gNativeGroups ? " native" : ""), "off, " + same); }

    printf("%d run, %d failed\n", gRun, gFailed);
    return gFailed ? 1 : 0;
}
