# Bisquik card binary — Hex Fiend binary template
# =================================================
# Parses the *unpacked* card payload (bisquik/support/card format.md, v0):
# the default output of tools/read-card.
#
#   ./tools/read-card fireball.bin      # produces the file this template reads
#
# Do NOT point it at a `read-card --raw` dump — that is still wrapped in the
# outer resource block (u32 header + usually LZSS-compressed body), which a
# binary template cannot decompress. Use the default (unpacked) output.
#
# Install: copy to ~/Library/Application Support/HexFiend/Templates/ then, with
# a card file open, choose it under Views > Binary Templates.

little_endian

# --- known-hash reverse maps (DJB2 / HashStr, lowercase 8-digit hex keys) ----
set ::KEY_NAMES [dict create \
    0x0fdabc3d level        0x1b5aad4d school      0x7c9e7894 time \
    0x1044fbf2 range        0x04d1000b duration    0xb7799ba5 subclass \
    0x0f71a6d2 flags        0x0f1be193 attrs       0x10159bab onadd \
    0x11122230 onremove     0x6c3b0ba6 onequip     0x2eb3dd89 onunequip \
    0xea7dce33 onattune     0xfc10dc76 onunattune  0xb7246ff1 onprepare \
    0xfb194694 onunprepare  0x4fd9a1bb onunconcentrate 0x1015f2af onuse \
    0x7b6beb2f viewdef       0xc28a5e25 preroll     0x4db588a4 postroll \
    0x7a686bec listattacks   0xf63d0595 castoffers  0x0551d870 spellcast \
    0xb3a19373 shortrest     0x901901d3 longrest    0xf83b9c24 damage \
    0x6cf556cb predamage     0x717acf02 levelup     0xbcedcc4b preparedspells \
    0x10614a06 state]

set ::SCOPE_NAMES [dict create \
    0xa8f5e793 assigned  0xc4b80ac2 equipped  0x459c2f9a attuned  0x13aa5d78 prepared]

proc name_for {map h} {
    set key [format 0x%08x $h]
    if {[dict exists $map $key]} { return [dict get $map $key] }
    return "?"
}

proc vtype_name {t} {
    switch $t {
        0 { return int }
        1 { return string }
        2 { return code }
        3 { return hook }
        4 { return state }
        default { return "UNKNOWN" }
    }
}

proc comp_name {t} {
    switch $t {
        0 { return uncompressed }
        1 { return LZSS }
        2 { return huffman }
        3 { return run-length }
        default { return "type-$t" }
    }
}

# --- one attribute (card format.md "Each attribute") ------------------------
proc read_attr {n} {
    set vt [uint8]
    set vtoff [expr {[pos] - 1}]
    section "attr $n ([vtype_name $vt])" {
        entry "value type" "[vtype_name $vt] ($vt)" 1 $vtoff
        set h [uint32]
        entry "name hash" "[format 0x%08x $h]  [name_for $::KEY_NAMES $h]" 4 [expr {[pos] - 4}]
        switch $vt {
            0 {
                set v [uint32]
                entry "value (int)" "$v  ([format 0x%x $v])" 4 [expr {[pos] - 4}]
            }
            1 { cstr "utf8" "value (string)" }
            2 { cstr "utf8" "value (code)" }
            3 {
                set sh [uint32]
                entry "scope hash" "[format 0x%08x $sh]  [name_for $::SCOPE_NAMES $sh]" 4 [expr {[pos] - 4}]
                cstr "utf8" "callback (code)"
            }
            4 {
                set nslots [uint8 "slot count"]
                for {set s 0} {$s < $nslots} {incr s} {
                    set sh [uint32]
                    entry "slot $s name hash" [format 0x%08x $sh] 4 [expr {[pos] - 4}]
                    int32 "slot $s init value"
                }
            }
            default {
                # Unknown value type: its length is unknowable, so we cannot
                # safely continue parsing this record.
                error "unknown attribute value type $vt at offset $vtoff"
            }
        }
    }
}

# --- one card (card format.md "Each card") ----------------------------------
proc read_card {n} {
    set start [pos]
    section "card $n" {
        set length  [uint24 "card data length"]
        set cardend [expr {$start + $length}]
        set kind    [ascii 1 "kind"]
        set title   [cstr "utf8" "title"]
        set nattrs  [uint8 "attribute count"]
        for {set a 0} {$a < $nattrs} {incr a} { read_attr $a }

        # padding to 4-byte alignment (payload-relative == file offset here),
        # so the description's u32 header is word-aligned
        set pad [expr {(-[pos]) % 4}]
        if {$pad > 0} { bytes $pad "align padding" }

        # description: an embedded resource data block (res archive.md)
        section "description" {
            set dh [uint32]
            entry "raw header" [format 0x%08x $dh] 4 [expr {[pos] - 4}]
            entry "uncompressed size" [expr {$dh >> 8}]
            set dct [expr {($dh >> 4) & 0xf}]
            entry "compression" "[comp_name $dct] ($dct)"
            set dbody [expr {$cardend - [pos]}]
            if {$dbody > 0} { bytes $dbody "data ([comp_name $dct])" }
        }
        sectionvalue "$kind  \"$title\"  ($length bytes)"
    }
}

# --- payload header (card format.md "Layout") -------------------------------
set ver   [uint8 "version"]
set count [uint8 "card count"]
for {set c 0} {$c < $count} {incr c} { read_card $c }
