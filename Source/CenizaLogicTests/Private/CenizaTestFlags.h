#pragma once

#include "Misc/AutomationTest.h"

/** Flags shared by every logic test: they run in the editor, in commandlets and in product filters. */
#define CENIZA_LOGIC_TEST_FLAGS (EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
