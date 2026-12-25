/* R7 factory default (embedded, Lone Star). This public checksum also lets
 * the loader recognize a factory application without a metadata page.
 * Self-built applications use their own length and SHA-256 in app_meta_t. */
static const struct {
    unsigned bytes;
    unsigned char digest[32];
} approved[] = {
    {54292, {245, 147, 3,  10, 61, 191, 32,  123, 68, 155, 16, 8,  121, 211, 227, 140,
             242, 56,  33, 89, 91, 42,  112, 249, 48, 187, 71, 53, 190, 92,  237, 123}}};
