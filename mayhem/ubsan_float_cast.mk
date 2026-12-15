# Extra makefile read after qmake's Makefile by mayhem/build.sh: adds $(FLOAT_CAST_RELAX) to the
# compile flags of the objects with a benign float-cast-overflow pattern only (qmake names each
# object after its source, in the build dir). Target-specific, so every other object keeps qmake's
# flags unchanged:
#  - the vendored muparserx (Traces/Math/parser/mp*.cpp): "is this double an integer" tests;
#  - Generator/generator.cpp: Generator::deactivate stores the (negative) dBm level as unsigned.
MUPARSERX_OBJS := $(patsubst %.cpp,%.o,$(notdir $(wildcard $(GUI_DIR)/Traces/Math/parser/mp*.cpp)))
ifeq ($(strip $(MUPARSERX_OBJS)),)
$(error no muparserx sources under GUI_DIR=$(GUI_DIR))
endif
$(MUPARSERX_OBJS) generator.o: CXXFLAGS += $(FLOAT_CAST_RELAX)
