#include "RiftTrialCheck.h"
#include "RiftPractice40.h"
#include <cstdio>
int main()
{
    const int failure = RiftTrials::CheckAll();
    std::printf("RIFT_TRIALS %s: count=%d failed=%d\n", failure ? "FAIL" : "PASS", RiftTrials::Total, failure);
    return failure != 0;
}
