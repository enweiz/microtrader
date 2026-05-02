#define _FILE_OFFSET_BITS 64
#ifndef SHARE_MEMORY_UTIL_H
#define SHARE_MEMORY_UTIL_H
#include<string>
#include<vector>

#define JOURNAL_PREFIX std::string("XSSE")        /**< journal file prefix */
#define JOURNAL_SUFFIX std::string("journal")    /**< journal file suffix */

class share_memory_util
{
public:
	inline static share_memory_util * get_instance()
	{
		static share_memory_util util;
		return &util;
	}

public:

	static void*  LoadPageBuffer(const std::string& path, long long size, bool isWriting, bool quickMode);

	static void   ReleasePageBuffer(void* buffer, long long size, bool quickMode);

	static bool FileExists(const std::string& filename);

};

#endif //YIJINJING_PAGEUTIL_H
