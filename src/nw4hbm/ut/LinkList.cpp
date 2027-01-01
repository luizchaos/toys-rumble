#include "nw4hbm/ut.h"

namespace nw4hbm {
namespace ut {

namespace detail {

LinkListImpl::~LinkListImpl() {
    Clear();
}

LinkListImpl::Iterator LinkListImpl::Erase(Iterator position) {
    Iterator next(position);
    return Erase(position, ++next);
}

void LinkListImpl::Clear() {
    Erase(GetBeginIter(), GetEndIter());
}

LinkListImpl::Iterator LinkListImpl::Insert(Iterator position, LinkListNode* node) {
    LinkListNode* next = position.node_;
    LinkListNode* prev = next->prev_;
    node->next_ = next;
    node->prev_ = prev;
    next->prev_ = node;
    prev->next_ = node;
    size_++;
    return Iterator(node);
}

LinkListImpl::Iterator LinkListImpl::Erase(LinkListNode* node) {
    LinkListNode* next = node->next_;
    LinkListNode* prev = node->prev_;
    next->prev_ = prev;
    prev->next_ = next;
    size_--;
    node->next_ = NULL;
    node->prev_ = NULL;
    return Iterator(next);
}

LinkListImpl::Iterator LinkListImpl::Erase(Iterator begin, Iterator end) {
    LinkListNode* node = begin.node_;
    LinkListNode* endNode = end.node_;
    while (node != endNode) {
        LinkListNode* next = node->next_;
        Erase(node);
        node = next;
    }
    return Iterator(endNode);
}

} // namespace detail

} // namespace ut
} // namespace nw4hbm
