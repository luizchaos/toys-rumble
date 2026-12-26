#include "game/script/CPpuRegister.h"

CPpuRegister::CPpuRegister() {}

CPpuRegister::~CPpuRegister() {}

void CPpuRegister::Reserve(u32 count) {
    if (!values_) {
        values_.reset(new std::vector<NPpu::CValue>);
    }
    values_->reserve(count);
}

NPpu::CValue CPpuRegister::Get(u32 index) const {
    if (values_ && index < values_->size()) {
        return (*values_)[index];
    }
    return NPpu::CValue();
}

void CPpuRegister::Set(u32 index, const NPpu::CValue& value) {
    if (!values_) {
        values_.reset(new std::vector<NPpu::CValue>);
    }
    u32 oldSize = values_->size();
    if (oldSize <= index) {
        values_->resize(index + 1);
        for (u32 i = oldSize; i < index; ++i) {
            (*values_)[i].SetInt(0);
        }
    }
    (*values_)[index] = value;
}

void CPpuRegister::Clear() {
    values_.reset();
}

void CPpuRegister::Swap(CPpuRegister* other) {
    if (other != NULL) {
        std::tr1::shared_ptr<std::vector<NPpu::CValue> > values = other->values_;
        other->values_ = values_;
        values_ = values;
    }
}
