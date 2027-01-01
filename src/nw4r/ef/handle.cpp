#include "nw4r/ef.h"

namespace nw4r {
namespace ef {

HandleBase::HandleBase() : id_(0), object_(NULL) {}

HandleBase& HandleBase::operator=(const HandleBase& other) {
    id_ = other.id_;
    object_ = other.object_;
    return *this;
}

HandleBase& HandleBase::operator=(LinkedObject* object) {
    if (object == NULL) {
        id_ = 0;
        object_ = NULL;
    } else {
        id_ = object->id;
        object_ = object;
    }
    return *this;
}

// A new object in the same place has another id
bool HandleBase::IsValid() const {
    if (object_ == NULL) {
        return false;
    }
    return id_ == object_->id;
}

LinkedObject* HandleBase::GetPtr() const {
    return IsValid() ? object_ : NULL;
}

} // namespace ef
} // namespace nw4r
