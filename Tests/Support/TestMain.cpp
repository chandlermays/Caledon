/*------------------------------
| File: TestMain.cpp
| Author: Chandler Mays
------------------------------*/
#include <gtest/gtest.h>

/*-------------------------------------------------------------------------------------------------------
| --- main: Runs every test. Defined here, in the test executable itself, because CaledonEngine.lib --- |
| ---       bundles lua.lib, whose lua.c also defines main; an object file's main always wins over  --- |
| ---       one found in a library, so the Lua interpreter can't be linked in by mistake            --- |
-------------------------------------------------------------------------------------------------------*/
int main(int argc, char** argv)
{
	::testing::InitGoogleTest(&argc, argv);
	return RUN_ALL_TESTS();
}
