// Stub OneWire.h that redirects to MockOneWire for unit testing.
// This file shadows the real OneWire library when this directory is first
// in the -I include path during test compilation.
#pragma once
#include "../mock_onewire_impl.h"
typedef MockOneWire OneWire;
