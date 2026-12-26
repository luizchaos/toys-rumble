#ifndef GAME_SCRIPT_CPPUREGISTER_H
#define GAME_SCRIPT_CPPUREGISTER_H

#include "game/script/NPpuVM.h"
#include <memory>
#include <vector>

// Values that the scripts keep in an object of the game. Most objects have none.
class CPpuRegister {
public:
    CPpuRegister();
    ~CPpuRegister();

    void Reserve(u32 count);
    NPpu::CValue Get(u32 index) const;
    void Set(u32 index, const NPpu::CValue& value);
    void Clear();
    void Swap(CPpuRegister* other);

private:
    std::tr1::shared_ptr<std::vector<NPpu::CValue> > values_;
};

#endif
