#include "runframework.h"

#include <iostream>
#include <gflags/gflags.h>

DEFINE_string(cfg, "", "cfg file");
int main(int argc, char *argv[])
{
    std::string usage("This program does nothing.  Sample usage:\n");
    usage += std::string(argv[0]) + "./bin/magic_matrix --cfg=./cfg/entry.json";
    gflags::SetUsageMessage(usage);

	if (argc < 2) {
		gflags::ShowUsageWithFlagsRestrict(argv[0], "magic_matrix");
		return 0;
	}

    gflags::ParseCommandLineFlags(&argc, &argv, true);

	magic_matrix::run_framwork::RunFrameWork framework(FLAGS_cfg.c_str());
	framework.Run();
	return 0;
}
