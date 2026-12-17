# Universal Remote index

The /codes manufacturer index reads FAT directory entries through the SD mount
(/sdcard) using opendir/readdir. It does not open every child folder, recurse
into the tree, or read CSV codes while showing the manufacturer letters.
Arduino File enumeration is the fallback if POSIX open is unavailable.

The letter mask and sorted manufacturer names are reused in RAM across menu
visits. The name cache is limited to 768 entries and an estimated 24 KiB budget;
if that budget or the free-heap floor is reached, only the letter mask is
retained and individual brand pages are streamed using the faster directory
scanner. Existing page limits are preserved. The index is discarded when
entering SD Explorer (which permits remount and edits). Use IR > Refresh remote
index after changing /codes outside the app. No index files or database changes
are written to the card. First opening still needs one directory scan.
Native USB CDC logs index time, cached names, completeness and free heap.

Blue loading feedback is serviced while indexing. Exact speed depends on SD
card and directory size; timing must be measured on hardware.
