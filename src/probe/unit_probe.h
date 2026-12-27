// Forced into every unit of the game (-include): its first global constructor, which reports that the unit has begun (unit_order.cpp).
#ifndef PROBE_UNIT_PROBE_H
#define PROBE_UNIT_PROBE_H
extern "C" int UnitOrder__Started(const char* unit);
static int sUnitProbe __attribute__((used)) = UnitOrder__Started(PORT_UNIT);
#endif
