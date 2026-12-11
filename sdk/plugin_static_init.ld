SECTIONS {
 .shvnx_initializers : ALIGN(8) {
    HIDDEN(__shvnx_init_start = .);
    KEEP(*(SORT_BY_INIT_PRIORITY(.init_array.*)))
    KEEP(*(.init_array))
    HIDDEN(__shvnx_init_end = .);
 } :data
}
INSERT AFTER .data;
