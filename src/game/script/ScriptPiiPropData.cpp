// The functions that the scripts use for the kinds of toys
#include <list>
#include <vector>

#include "game/core/Random.h"
#include "game/script/CPpuEngine.h"
#include "game/session/CPlayer.h"
#include "game/session/IGameSession.h"
#include "game/toys/CPiiCollectionBox.h"
#include "game/toys/CPiiPersonalData.h"
#include "game/toys/PiiPropData.h"
#include "game/toys/PiiSpeciesData.h"

const int MAX_EVOLUTION_COUNT = 7;

// The species that a toy can change into
struct EvolutionData {
    u16 species[MAX_EVOLUTION_COUNT];
    u16 levelCount; // How many of them, from the first one, need only a level
};

extern const EvolutionData gEvolutionData[494];
extern const u16 gFirstSpecies[496];

const EvolutionData gEvolutionData[494] = {
    {{0}, 0}, {{2}, 1}, {{3}, 1}, {{0}, 0}, {{5}, 1}, {{6}, 1}, {{0}, 0}, {{8}, 1}, {{9}, 1}, {{0}, 0}, {{11}, 1},
    {{12}, 1}, {{0}, 0}, {{14}, 1}, {{15}, 1}, {{0}, 0}, {{17}, 1}, {{18}, 1}, {{0}, 0}, {{20}, 1}, {{0}, 0},
    {{22}, 1}, {{0}, 0}, {{24}, 1}, {{0}, 0}, {{26}, 0}, {{0}, 0}, {{28}, 1}, {{0}, 0}, {{30}, 1}, {{31}, 0},
    {{0}, 0}, {{33}, 1}, {{34}, 0}, {{0}, 0}, {{36}, 0}, {{0}, 0}, {{38}, 0}, {{0}, 0}, {{40}, 0}, {{0}, 0},
    {{42}, 1}, {{169}, 0}, {{44}, 1}, {{45, 182}, 0}, {{0}, 0}, {{47}, 1}, {{0}, 0}, {{49}, 1}, {{0}, 0}, {{51}, 1},
    {{0}, 0}, {{53}, 1}, {{0}, 0}, {{55}, 1}, {{0}, 0}, {{57}, 1}, {{0}, 0}, {{59}, 0}, {{0}, 0}, {{61}, 1},
    {{62, 186}, 0}, {{0}, 0}, {{64}, 1}, {{65}, 0}, {{0}, 0}, {{67}, 1}, {{68}, 0}, {{0}, 0}, {{70}, 1}, {{71}, 0},
    {{0}, 0}, {{73}, 1}, {{0}, 0}, {{75}, 1}, {{76}, 0}, {{0}, 0}, {{78}, 1}, {{0}, 0}, {{80, 199}, 1}, {{0}, 0},
    {{82}, 1}, {{462}, 0}, {{0}, 0}, {{85}, 1}, {{0}, 0}, {{87}, 1}, {{0}, 0}, {{89}, 1}, {{0}, 0}, {{91}, 0},
    {{0}, 0}, {{93}, 1}, {{94}, 0}, {{0}, 0}, {{208}, 0}, {{97}, 1}, {{0}, 0}, {{99}, 1}, {{0}, 0}, {{101}, 1},
    {{0}, 0}, {{103}, 0}, {{0}, 0}, {{105}, 1}, {{0}, 0}, {{0}, 0}, {{0}, 0}, {{463}, 0}, {{110}, 1}, {{0}, 0},
    {{112}, 1}, {{464}, 0}, {{242}, 0}, {{465}, 0}, {{0}, 0}, {{117}, 1}, {{230}, 0}, {{119}, 1}, {{0}, 0},
    {{121}, 0}, {{0}, 0}, {{0}, 0}, {{212}, 0}, {{0}, 0}, {{466}, 0}, {{467}, 0}, {{0}, 0}, {{0}, 0}, {{130}, 1},
    {{0}, 0}, {{0}, 0}, {{0}, 0}, {{470, 471, 135, 134, 136, 196, 197}, 0}, {{0}, 0}, {{0}, 0}, {{0}, 0}, {{233}, 0},
    {{139}, 1}, {{0}, 0}, {{141}, 1}, {{0}, 0}, {{0}, 0}, {{0}, 0}, {{0}, 0}, {{0}, 0}, {{0}, 0}, {{148}, 1},
    {{149}, 1}, {{0}, 0}, {{0}, 0}, {{0}, 0}, {{153}, 1}, {{154}, 1}, {{0}, 0}, {{156}, 1}, {{157}, 1}, {{0}, 0},
    {{159}, 1}, {{160}, 1}, {{0}, 0}, {{162}, 1}, {{0}, 0}, {{164}, 1}, {{0}, 0}, {{166}, 1}, {{0}, 0}, {{168}, 1},
    {{0}, 0}, {{0}, 0}, {{171}, 1}, {{0}, 0}, {{25}, 0}, {{35}, 0}, {{39}, 0}, {{176}, 0}, {{468}, 0}, {{178}, 1},
    {{0}, 0}, {{180}, 1}, {{181}, 1}, {{0}, 0}, {{0}, 0}, {{184}, 1}, {{0}, 0}, {{0}, 0}, {{0}, 0}, {{188}, 1},
    {{189}, 1}, {{0}, 0}, {{424}, 0}, {{192}, 0}, {{0}, 0}, {{469}, 0}, {{195}, 1}, {{0}, 0}, {{0}, 0}, {{0}, 0},
    {{430}, 0}, {{0}, 0}, {{429}, 0}, {{0}, 0}, {{0}, 0}, {{0}, 0}, {{205}, 1}, {{0}, 0}, {{0}, 0}, {{472}, 0},
    {{0}, 0}, {{210}, 1}, {{0}, 0}, {{0}, 0}, {{0}, 0}, {{0}, 0}, {{0}, 0}, {{461}, 0}, {{217}, 1}, {{0}, 0},
    {{219}, 1}, {{0}, 0}, {{221}, 1}, {{473}, 0}, {{0}, 0}, {{224}, 1}, {{0}, 0}, {{0}, 0}, {{0}, 0}, {{0}, 0},
    {{229}, 1}, {{0}, 0}, {{0}, 0}, {{232}, 1}, {{0}, 0}, {{474}, 0}, {{0}, 0}, {{0}, 0}, {{107, 106, 237}, 0},
    {{0}, 0}, {{124}, 1}, {{125}, 1}, {{126}, 1}, {{0}, 0}, {{0}, 0}, {{0}, 0}, {{0}, 0}, {{0}, 0}, {{247}, 1},
    {{248}, 1}, {{0}, 0}, {{0}, 0}, {{0}, 0}, {{0}, 0}, {{253}, 1}, {{254}, 1}, {{0}, 0}, {{256}, 1}, {{257}, 1},
    {{0}, 0}, {{259}, 1}, {{260}, 1}, {{0}, 0}, {{262}, 1}, {{0}, 0}, {{264}, 1}, {{0}, 0}, {{266, 268}, 0},
    {{267}, 1}, {{0}, 0}, {{269}, 1}, {{0}, 0}, {{271}, 1}, {{272}, 0}, {{0}, 0}, {{274}, 1}, {{275}, 0}, {{0}, 0},
    {{277}, 1}, {{0}, 0}, {{279}, 1}, {{0}, 0}, {{281}, 1}, {{282, 475}, 1}, {{0}, 0}, {{284}, 1}, {{0}, 0},
    {{286}, 1}, {{0}, 0}, {{288}, 1}, {{289}, 1}, {{0}, 0}, {{291, 292}, 0}, {{0}, 0}, {{0}, 0}, {{294}, 1},
    {{295}, 1}, {{0}, 0}, {{297}, 1}, {{0}, 0}, {{183}, 0}, {{476}, 0}, {{301}, 0}, {{0}, 0}, {{0}, 0}, {{0}, 0},
    {{305}, 1}, {{306}, 1}, {{0}, 0}, {{308}, 1}, {{0}, 0}, {{310}, 1}, {{0}, 0}, {{0}, 0}, {{0}, 0}, {{0}, 0},
    {{0}, 0}, {{407}, 0}, {{317}, 1}, {{0}, 0}, {{319}, 1}, {{0}, 0}, {{321}, 1}, {{0}, 0}, {{323}, 1}, {{0}, 0},
    {{0}, 0}, {{326}, 1}, {{0}, 0}, {{0}, 0}, {{329}, 1}, {{330}, 1}, {{0}, 0}, {{332}, 1}, {{0}, 0}, {{334}, 1},
    {{0}, 0}, {{0}, 0}, {{0}, 0}, {{0}, 0}, {{0}, 0}, {{340}, 1}, {{0}, 0}, {{342}, 1}, {{0}, 0}, {{344}, 1},
    {{0}, 0}, {{346}, 1}, {{0}, 0}, {{348}, 1}, {{0}, 0}, {{350}, 0}, {{0}, 0}, {{0}, 0}, {{0}, 0}, {{354}, 1},
    {{0}, 0}, {{356}, 1}, {{477}, 0}, {{0}, 0}, {{0}, 0}, {{0}, 0}, {{202}, 1}, {{362, 478}, 1}, {{0}, 0}, {{364}, 1},
    {{365}, 1}, {{0}, 0}, {{367, 368}, 0}, {{0}, 0}, {{0}, 0}, {{0}, 0}, {{0}, 0}, {{372}, 1}, {{373}, 1}, {{0}, 0},
    {{375}, 1}, {{376}, 1}, {{0}, 0}, {{0}, 0}, {{0}, 0}, {{0}, 0}, {{0}, 0}, {{0}, 0}, {{0}, 0}, {{0}, 0}, {{0}, 0},
    {{0}, 0}, {{0}, 0}, {{388}, 1}, {{389}, 1}, {{0}, 0}, {{391}, 1}, {{392}, 1}, {{0}, 0}, {{394}, 1}, {{395}, 1},
    {{0}, 0}, {{397}, 1}, {{398}, 1}, {{0}, 0}, {{400}, 1}, {{0}, 0}, {{402}, 1}, {{0}, 0}, {{404}, 1}, {{405}, 1},
    {{0}, 0}, {{315}, 0}, {{0}, 0}, {{409}, 1}, {{0}, 0}, {{411}, 1}, {{0}, 0}, {{413, 414}, 0}, {{0}, 0}, {{0}, 0},
    {{416}, 0}, {{0}, 0}, {{0}, 0}, {{419}, 1}, {{0}, 0}, {{421}, 1}, {{0}, 0}, {{423}, 1}, {{0}, 0}, {{0}, 0},
    {{426}, 1}, {{0}, 0}, {{428}, 0}, {{0}, 0}, {{0}, 0}, {{0}, 0}, {{432}, 1}, {{0}, 0}, {{358}, 0}, {{435}, 1},
    {{0}, 0}, {{437}, 1}, {{0}, 0}, {{185}, 0}, {{122}, 0}, {{113}, 0}, {{0}, 0}, {{0}, 0}, {{444}, 1}, {{445}, 1},
    {{0}, 0}, {{143}, 0}, {{448}, 0}, {{0}, 0}, {{450}, 1}, {{0}, 0}, {{452}, 1}, {{0}, 0}, {{454}, 1}, {{0}, 0},
    {{0}, 0}, {{457}, 1}, {{0}, 0}, {{226}, 0}, {{460}, 1}, {{0}, 0}, {{0}, 0}, {{0}, 0}, {{0}, 0}, {{0}, 0},
    {{0}, 0}, {{0}, 0}, {{0}, 0}, {{0}, 0}, {{0}, 0}, {{0}, 0}, {{0}, 0}, {{0}, 0}, {{0}, 0}, {{0}, 0}, {{0}, 0},
    {{0}, 0}, {{0}, 0}, {{0}, 0}, {{0}, 0}, {{0}, 0}, {{0}, 0}, {{0}, 0}, {{0}, 0}, {{0}, 0}, {{0}, 0}, {{0}, 0},
    {{0}, 0}, {{0}, 0}, {{0}, 0}, {{0}, 0}, {{0}, 0}, {{0}, 0}, {{0}, 0},
};

// The first species of each family
const u16 gFirstSpecies[496] = {
    0, 1, 1, 1, 4, 4, 4, 7, 7, 7, 10, 10, 10, 13, 13, 13, 16, 16, 16, 19, 19, 21, 21, 23, 23, 172, 172, 27, 27, 29,
    29, 29, 32, 32, 32, 173, 173, 37, 37, 174, 174, 41, 41, 43, 43, 43, 46, 46, 48, 48, 50, 50, 52, 52, 54, 54, 56,
    56, 58, 58, 60, 60, 60, 63, 63, 63, 66, 66, 66, 69, 69, 69, 72, 72, 74, 74, 74, 77, 77, 79, 79, 81, 81, 83, 84,
    84, 86, 86, 88, 88, 90, 90, 92, 92, 92, 95, 96, 96, 98, 98, 100, 100, 102, 102, 104, 104, 236, 236, 108, 109, 109,
    111, 111, 440, 114, 115, 116, 116, 118, 118, 120, 120, 439, 123, 238, 239, 240, 127, 128, 129, 129, 131, 132, 133,
    133, 133, 133, 137, 138, 138, 140, 140, 142, 446, 144, 145, 146, 147, 147, 147, 150, 151, 152, 152, 152, 155, 155,
    155, 158, 158, 158, 161, 161, 163, 163, 165, 165, 167, 167, 41, 170, 170, 172, 173, 174, 175, 175, 177, 177, 179,
    179, 179, 43, 298, 298, 438, 60, 187, 187, 187, 190, 191, 191, 193, 194, 194, 133, 133, 198, 79, 200, 201, 360,
    203, 204, 204, 206, 207, 95, 209, 209, 211, 123, 213, 214, 215, 216, 216, 218, 218, 220, 220, 222, 223, 223, 225,
    458, 227, 228, 228, 116, 231, 231, 137, 234, 235, 236, 236, 238, 239, 240, 241, 440, 243, 244, 245, 246, 246, 246,
    249, 250, 251, 252, 252, 252, 255, 255, 255, 258, 258, 258, 261, 261, 263, 263, 265, 265, 265, 265, 265, 270, 270,
    270, 273, 273, 273, 276, 276, 278, 278, 280, 280, 280, 283, 283, 285, 285, 287, 287, 287, 290, 290, 290, 293, 293,
    293, 296, 296, 298, 299, 300, 300, 302, 303, 304, 304, 304, 307, 307, 309, 309, 311, 312, 313, 314, 406, 316, 316,
    318, 318, 320, 320, 322, 322, 324, 325, 325, 327, 328, 328, 328, 331, 331, 333, 333, 335, 336, 337, 338, 339, 339,
    341, 341, 343, 343, 345, 345, 347, 347, 349, 349, 351, 352, 353, 353, 355, 355, 357, 433, 359, 360, 361, 361, 363,
    363, 363, 366, 366, 366, 369, 370, 371, 371, 371, 374, 374, 374, 377, 378, 379, 380, 381, 382, 383, 384, 385, 386,
    387, 387, 387, 390, 390, 390, 393, 393, 393, 396, 396, 396, 399, 399, 401, 401, 403, 403, 403, 406, 406, 408, 408,
    410, 410, 412, 412, 412, 415, 415, 417, 418, 418, 420, 420, 422, 422, 190, 425, 425, 427, 427, 200, 198, 431, 431,
    433, 434, 434, 436, 436, 438, 439, 440, 441, 442, 443, 443, 443, 446, 447, 447, 449, 449, 451, 451, 453, 453, 455,
    456, 456, 458, 459, 459, 215, 81, 108, 111, 114, 239, 240, 175, 193, 133, 133, 207, 220, 137, 280, 299, 355, 361,
    479, 480, 481, 482, 483, 484, 485, 486, 487, 488, 489, 490, 491, 492, 493, 0, 0,
};

int GetToyProp(NPpu::CEngine* engine) {
    int form = engine->FetchArgumentCount() >= 2 ? engine->PopInt() : 0;
    const PiiSpeciesData* data = GetSpeciesData(static_cast<u16>(engine->PopInt()), static_cast<u8>(form));
    engine->PushInt(reinterpret_cast<int>(data));
    return 0;
}

int GetPropSpecies(NPpu::CEngine* engine) {
    const PiiSpeciesData* data = static_cast<CPpuEngine*>(engine)->PopSpeciesData();
    engine->PushInt(data != NULL ? static_cast<u16>(data->GetSpecies()) : 0);
    return 0;
}

int GetPropForm(NPpu::CEngine* engine) {
    const PiiSpeciesData* data = static_cast<CPpuEngine*>(engine)->PopSpeciesData();
    engine->PushInt(data != NULL ? static_cast<u8>(data->GetForm()) : 0);
    return 0;
}

int GetPropBoneType(NPpu::CEngine* engine) {
    const PiiSpeciesData* data = static_cast<CPpuEngine*>(engine)->PopSpeciesData();
    engine->PushInt(data != NULL ? data->GetBoneType() : 0);
    return 0;
}

int GetPropFlyHeight(NPpu::CEngine* engine) {
    const PiiSpeciesData* data = static_cast<CPpuEngine*>(engine)->PopSpeciesData();
    engine->PushInt(data != NULL ? data->GetFlyHeight() : 0);
    return 0;
}

int GetPropASize(NPpu::CEngine* engine) {
    const PiiSpeciesData* data = static_cast<CPpuEngine*>(engine)->PopSpeciesData();
    engine->PushInt(data != NULL ? data->GetSize() : 0);
    return 0;
}

int GetPropType1(NPpu::CEngine* engine) {
    const PiiSpeciesData* data = static_cast<CPpuEngine*>(engine)->PopSpeciesData();
    engine->PushInt(data != NULL ? data->GetFirstType() : 0);
    return 0;
}

int GetPropType2(NPpu::CEngine* engine) {
    const PiiSpeciesData* data = static_cast<CPpuEngine*>(engine)->PopSpeciesData();
    engine->PushInt(data != NULL ? data->GetSecondType() : 0);
    return 0;
}

int GetPropGenderVector(NPpu::CEngine* engine) {
    const PiiSpeciesData* data = static_cast<CPpuEngine*>(engine)->PopSpeciesData();
    engine->PushInt(data != NULL ? static_cast<u8>(data->GetFemaleRate()) : 255);
    return 0;
}

int GetPropWalkSpeedFactor(NPpu::CEngine* engine) {
    const PiiSpeciesData* data = static_cast<CPpuEngine*>(engine)->PopSpeciesData();
    engine->PushFloat(data != NULL ? data->GetWalkSpeed() : 1.0f);
    return 0;
}

int GetPropWalkAnimationRate(NPpu::CEngine* engine) {
    const PiiSpeciesData* data = static_cast<CPpuEngine*>(engine)->PopSpeciesData();
    engine->PushFloat(data != NULL ? data->GetWalkMotionRate() : 1.0f);
    return 0;
}

int IsPropMaleOnly(NPpu::CEngine* engine) {
    const PiiSpeciesData* data = static_cast<CPpuEngine*>(engine)->PopSpeciesData();
    engine->PushInt(data != NULL ? data->IsMaleOnly() : 0);
    return 0;
}

int IsPropFemaleOnly(NPpu::CEngine* engine) {
    const PiiSpeciesData* data = static_cast<CPpuEngine*>(engine)->PopSpeciesData();
    engine->PushInt(data != NULL ? data->IsFemaleOnly() : 0);
    return 0;
}

int IsPropGenderUnknown(NPpu::CEngine* engine) {
    const PiiSpeciesData* data = static_cast<CPpuEngine*>(engine)->PopSpeciesData();
    engine->PushInt(data != NULL ? data->HasNoSex() : 1);
    return 0;
}

int IsPropFlier(NPpu::CEngine* engine) {
    const PiiSpeciesData* data = static_cast<CPpuEngine*>(engine)->PopSpeciesData();
    engine->PushInt(data != NULL ? data->IsFlying() : 0);
    return 0;
}

int GetPropAttackEffect(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    NPpu::CValue value;
    game->Pop(value);
    int type = value.ToInt();
    const PiiSpeciesData* data = game->PopSpeciesData();
    game->PushInt(data != NULL ? data->GetEffect(type) : 0);
    return 0;
}

int InitToyProps(NPpu::CEngine* engine) {
    int columnCount = engine->PopInt();
    IGameSession::GetInstance()->GetPropData()->SetColumnCount(columnCount);
    engine->PushNull();
    return 0;
}

int SetProp(NPpu::CEngine* engine) {
    NPpu::CValue value;
    engine->Pop(value);
    int column = engine->PopInt();
    const PiiSpeciesData* data = static_cast<CPpuEngine*>(engine)->PopSpeciesData();
    if (data != NULL) {
        PiiPropData* props = IGameSession::GetInstance()->GetPropData();
        int form = data->GetForm();
        int species = data->GetSpecies();
        props->SetProperty(static_cast<u16>(species), static_cast<u8>(form), PiiPropData::ONE_FORM, column, value,
                           engine);
    }
    engine->PushNull();
    return 0;
}

// The arguments are the kind of toy, and then a value for each column
int SetProps(NPpu::CEngine* engine, int range) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    PiiPropData* props = IGameSession::GetInstance()->GetPropData();
    int column = game->FetchArgumentCount() - 1;
    NPpu::CValue kind;
    game->GetArgument(column, kind);
    const PiiSpeciesData* data = reinterpret_cast<const PiiSpeciesData*>(kind.ToInt());
    int species = data->GetSpecies();
    int form = data->GetForm();
    for (--column; column >= 0; --column) {
        NPpu::CValue value;
        game->Pop(value);
        props->SetProperty(static_cast<u16>(species), static_cast<u8>(form), range, column, value, game);
    }
    game->Pop(kind);
    game->PushNull();
    return 0;
}

int SetPropAll(NPpu::CEngine* engine) {
    return SetProps(engine, PiiPropData::ONE_FORM);
}

int SetPropAllForAllForm(NPpu::CEngine* engine) {
    return SetProps(engine, PiiPropData::ALL_FORMS);
}

int GetProp(NPpu::CEngine* engine) {
    int column = engine->PopInt();
    const PiiSpeciesData* data = static_cast<CPpuEngine*>(engine)->PopSpeciesData();
    if (data != NULL) {
        PiiPropData* props = IGameSession::GetInstance()->GetPropData();
        int form = data->GetForm();
        int species = data->GetSpecies();
        NPpu::CValue value = props->GetProperty(static_cast<u16>(species), static_cast<u8>(form), column);
        engine->Push(value);
    } else {
        engine->PushNull();
    }
    return 0;
}

int SetMoves(NPpu::CEngine* engine, int range) {
    int count = engine->FetchArgumentCount();
    std::vector<s16> values(count - 1);
    while (count >= 2) {
        values[count - 2] = engine->PopInt();
        --count;
    }
    const PiiSpeciesData* data = static_cast<CPpuEngine*>(engine)->PopSpeciesData();
    if (data != NULL) {
        PiiPropData* props = IGameSession::GetInstance()->GetPropData();
        int form = data->GetForm();
        int species = data->GetSpecies();
        props->SetMoves(static_cast<u16>(species), static_cast<u8>(form), range, values);
    }
    engine->PushNull();
    return 0;
}

int SetPropAttackLevel(NPpu::CEngine* engine) {
    return SetMoves(engine, PiiPropData::ONE_FORM);
}

int SetPropAttackLevelForAllForm(NPpu::CEngine* engine) {
    return SetMoves(engine, PiiPropData::ALL_FORMS);
}

// Fills an array with the moves of some levels or groups. A zero ends it.
int GetPropAttackLevel(NPpu::CEngine* engine) {
    int argumentCount = engine->FetchArgumentCount();
    std::list<int> levels;
    for (int i = 3; i < argumentCount; ++i) {
        levels.push_front(engine->PopInt());
    }
    int size;
    NPpu::CValue* output = engine->PopArray(&size);
    const PiiSpeciesData* data = static_cast<CPpuEngine*>(engine)->PopSpeciesData();
    NPpu::CValue* begin = output;
    NPpu::CValue* end = begin + size;
    if (size > 0 && data != NULL) {
        int species = data->GetSpecies();
        int form = data->GetForm();
        PiiPropData* props = IGameSession::GetInstance()->GetPropData();
        for (std::list<int>::const_iterator level = levels.begin(); level != levels.end(); ++level) {
            std::vector<s16> moves = props->GetMoves(static_cast<u16>(species), static_cast<u8>(form), *level);
            for (std::vector<s16>::iterator move = moves.begin(); move != moves.end(); ++move) {
                output->SetInt(*move);
                ++output;
                if (output == end) {
                    goto finish;
                }
            }
        }
    }
finish:
    if (output != end) {
        output->SetInt(0);
    } else if (end != begin) {
        (end - 1)->SetInt(0);
    }
    engine->PushInt(output - begin);
    return 0;
}

int GetPropGenderByRnd(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    u32 random = game->FetchArgumentCount() < 2 ? Random::GetInt(0, 255) : game->PopInt();
    const PiiSpeciesData* data = game->PopSpeciesData();
    int sex = PiiSpeciesData::SEX_NONE;
    if (data) {
        int rate = data->GetFemaleRate() & 0xFF;
        switch (rate) {
        case 0:
            sex = PiiSpeciesData::SEX_MALE;
            break;
        case 254:
            sex = PiiSpeciesData::SEX_FEMALE;
            break;
        case 255:
            sex = PiiSpeciesData::SEX_NONE;
            break;
        default:
            sex = (random & 0xFF) < rate;
            break;
        }
    }
    game->PushInt(sex);
    return 0;
}

int GetPropCollectionType(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    const PiiSpeciesData* data = game->PopSpeciesData();
    if (data) {
        int species = data->GetSpecies();
        game->PushInt(IGameSession::GetInstance()->GetCollectionBox()->GetState(species));
    } else {
        game->PushNull();
    }
    return 0;
}

int SetPropCollectionBRR(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    int rank = game->PopInt();
    int difficulty = game->PopInt();
    const PiiSpeciesData* data = game->PopSpeciesData();
    if (data) {
        int species = data->GetSpecies();
        IGameSession::GetInstance()->GetCollectionBox()->SetRank(species, difficulty, rank);
    }
    game->PushNull();
    return 0;
}

int GetPropDefeatCount(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    const PiiSpeciesData* data = game->PopSpeciesData();
    if (data) {
        int species = data->GetSpecies();
        game->PushInt(IGameSession::GetInstance()->GetCollectionBox()->GetDefeatCount(species));
    } else {
        game->PushNull();
    }
    return 0;
}

int GetRootSpecies(NPpu::CEngine* engine) {
    int species = engine->PopInt();
    engine->PushInt(gFirstSpecies[species]);
    return 0;
}

int GetNextEvolution(NPpu::CEngine* engine) {
    NPpu::CValue* output = engine->PopReference();
    int kind = engine->PopInt();
    int species = engine->PopInt();
    int count = 0;
    if (kind == 0) {
        for (count = 0; count < gEvolutionData[species].levelCount; ++count) {
            output[count].SetInt(gEvolutionData[species].species[count]);
        }
    } else if (kind == 1) {
        for (count = 0; count < MAX_EVOLUTION_COUNT && gEvolutionData[species].species[count]; ++count) {
            output[count].SetInt(gEvolutionData[species].species[count]);
        }
    }
    engine->PushInt(count);
    return 0;
}

int GetTypeOnTypeEfficacy(NPpu::CEngine* engine) {
    int targetType = engine->PopInt();
    int attackType = engine->PopInt();
    engine->PushInt(GetTypeEffect(attackType, targetType));
    return 0;
}
