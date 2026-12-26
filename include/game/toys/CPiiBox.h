#ifndef GAME_TOYS_CPIIBOX_H
#define GAME_TOYS_CPIIBOX_H

#include <list>
#include <memory>

#include "types.h"

class CPiiPersonalData;

// Incomplete. The toys of a player or of the team.
class CPiiBox {
public:
    typedef std::list<std::tr1::shared_ptr<CPiiPersonalData> > ToyList;

    ~CPiiBox();

    bool AddToy(std::tr1::shared_ptr<CPiiPersonalData> toy);

    u32 GetCount() const { return toys_.size(); }
    ToyList& GetToys() { return toys_; }

private:
    int type_;
    int capacity_;
    ToyList toys_;
};

#endif
