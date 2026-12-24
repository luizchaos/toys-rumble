#ifndef GAME_CORE_ICALCDRAW_H
#define GAME_CORE_ICALCDRAW_H

// Something that changes in each frame
class ICalc {
public:
    virtual ~ICalc() {}
    virtual void Calc() = 0;
    virtual void CalcMtx() {}
};

// Something that also appears on the screen
class ICalcDraw : public ICalc {
public:
    virtual void CalcView() {}
    virtual void Draw() = 0;
};

#endif
