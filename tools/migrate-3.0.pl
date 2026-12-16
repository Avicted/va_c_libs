# SPDX-License-Identifier: MPL-2.0
# Rewrites va_c_libs 2.x identifiers to the 3.0 names, in place; prints the files it changed.
use strict; use warnings;
my %m;
# arena API
for my $f (qw(destroy alloc create create_reserve used_size realloc alloc_aligned total_size expand strdup reset printf pos pop_to alloc_array strndup alloc_zero vprintf alloc_array_zero temp_end temp_begin)) { $m{"arena_$f"} = "va_arena_$f"; }
$m{arena_t}='va_arena_t'; $m{arena_temp_t}='va_arena_temp_t';
# arena macros
$m{VA_PUSH_ARRAY}='VA_ARENA_PUSH_ARRAY'; $m{VA_PUSH_ARRAY_ZERO}='VA_ARENA_PUSH_ARRAY_ZERO';
$m{VA_PUSH_STRUCT}='VA_ARENA_PUSH_STRUCT'; $m{VA_PUSH_STRUCT_ZERO}='VA_ARENA_PUSH_STRUCT_ZERO';
$m{VA_ALIGNOF}='VA_ARENA_ALIGNOF'; $m{VA_ALIGNAS}='VA_ARENA_ALIGNAS'; $m{VA_PRINTF}='VA_ARENA_PRINTF';
for my $x (qw(POISON UNPOISON ASAN HEADER_SIZE NO_LAST DEFAULT_ALIGNMENT DEFAULT_COMMIT_STEP)) { $m{"VA_$x"}="VA_ARENA__$x"; }
# arena internals
$m{align_up}='va_arena__align_up'; $m{va_add_overflow_size}='va_arena__add_overflow_size';
$m{va_is_power_of_two}='va_arena__is_power_of_two'; $m{va_page_size}='va_arena__page_size';
$m{va_vm_reserve}='va_arena__vm_reserve'; $m{va_vm_commit}='va_arena__vm_commit';
$m{va_vm_release}='va_arena__vm_release'; $m{va_ensure}='va_arena__ensure';
$m{va_poison}='va_arena__poison'; $m{va_alloc_any}='va_arena__alloc_any';
# string API
$m{va_str}='va_str_from'; $m{va_strn}='va_str_from_n'; $m{va_view}='va_str_view';
for my $f (qw(copy_to dup eq eq_ci cmp starts_with ends_with contains index_of last_index_of index_of_char count
  trim trim_left trim_right trim_chars substr slice strip_prefix strip_suffix split_next split_next_str next_token cut split
  parse_bool parse_double parse_float parse_i32 parse_int parse_long reserve append append_char append_cstr append_repeat appendf
  join append_hex append_json_escaped append_unescaped append_hex_decoded to_upper to_lower reverse replace_all pad_right cstr)) { $m{"va_$f"}="va_str_$f"; }
for my $f (qw(builder builder_cap builder_from builder_free builder_reset builder_arena builder_t builder_s)) { $m{"va_$f"}="va_str_$f"; }
$m{va__is_ws}='va_str__is_ws'; $m{va__hex_val}='va_str__hex_val'; $m{va__to_lower_c}='va_str__to_lower_c'; $m{va__to_upper_c}='va_str__to_upper_c';
$m{VA_LIT}='VA_STR_LIT'; $m{VA_FMT}='VA_STR_FMT'; $m{VA_STRING_PRINTF}='VA_STR__PRINTF';
$m{VA_STRING_MALLOC}='VA_STR_MALLOC'; $m{VA_STRING_REALLOC}='VA_STR_REALLOC'; $m{VA_STRING_FREE}='VA_STR_FREE';
$m{VA_STRING_ARENA}='VA_STR_ARENA'; $m{VA_STRING_IMPLEMENTATION}='VA_STR_IMPLEMENTATION'; $m{VA_STRING_IMPLEMENTED}='VA_STR_IMPLEMENTED';
my $re = join '|', sort { length($b) <=> length($a) } keys %m;
local $/;
for my $file (@ARGV) {
  open my $in,'<',$file or die; my $s=<$in>; close $in;
  my $o=$s; $s =~ s/\b($re)\b/$m{$1}/g;
  if ($s ne $o) { open my $out,'>',$file or die; print $out $s; close $out; print "$file\n"; }
}
