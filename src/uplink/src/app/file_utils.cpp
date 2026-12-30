#include <iostream>

#include "utility/tfilesys.h"

#include "app/file_utils.h"

#include "mmgr.h"


bool FileExists ( char const *filename )
{

	return TFileSysGetFileSize ( filename ) != 0;

}
