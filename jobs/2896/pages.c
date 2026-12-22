// Prints what the heap goal reads on macOS (heap_avail.ail): four counts of vm_statistics64 at the byte offsets it uses.
#include <mach/mach.h>
#include <stdio.h>
#include <string.h>
int main(void) {
    char b[256] = {0};
    mach_msg_type_number_t n = 38;
    int r = host_statistics64(mach_host_self(), HOST_VM_INFO64, (host_info64_t)b, &n);
    unsigned f, p, s, x;
    memcpy(&f, b, 4); memcpy(&p, b + 88, 4); memcpy(&s, b + 92, 4); memcpy(&x, b + 136, 4);
    vm_size_t pg = 0; host_page_size(mach_host_self(), &pg);
    printf("rc %d words %u page %lu free %u purgeable %u speculative %u file-backed %u available %.2f GB\n", r, n,
           (unsigned long)pg, f, p, s, x, ((double)f + p + x - s) * pg / (1 << 30));
}
