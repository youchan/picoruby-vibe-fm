# Draft: mruby/c issue (not filed)

Status: draft only. Not filed anywhere; decide where (mrubyc/mrubyc or picoruby/picoruby) before filing.

## Title

Arithmetic on `self` inside a method defined on Float raises NoMethodError

## Description

A method added to `Float` in Ruby cannot do arithmetic on `self`:

```ruby
class Float
  def twice;   self * 2;   end
  def twice_f; self * 2.0; end
  def plus1;   self + 1;   end
end

x = 0.7
puts x * 10        # => 7.0 (fine at the top level)
puts 0.7.twice_f   # NoMethodError: undefined local variable or method '*' for Float
puts 0.7.plus1     # NoMethodError (same)
puts 0.7.twice     # NoMethodError (same)
```

It looks as if `self` inside the method does not reach `OP_MUL` / `OP_ADD` as a Float value, so the VM falls back to
sending `*` / `+`, which Float does not define as methods.

## Environment

- mruby/c as bundled in PicoRuby 7c6afa89 (picoruby-mrubyc/lib/mrubyc, release4.0.0-80-gbbfbff3)
- `MRBC_USE_FLOAT=2`, `MRBC_USE_MATH=0`, boxing: default (no NaN boxing)
- wasm32-freestanding (clang from Zig 0.13.0); bytecode from PicoRuby's mrbc (Prism)

## Workaround used in picoruby-vibe-fm

`Float#round(digits)` is implemented in C (`mrbgems/picoruby-vibe/src/vibe.c`, `c_float_round`).

---

# Draft 2 (not filed): an allocation over 64 KB traps with the default MRBC_ALLOC_FLI_BIT_WIDTH (9)

With a 4 MB heap, `a = []; 8000.times { |i| a << "string #{i}" }` ends in a trap (wasm `unreachable`) once the array's
buffer passes 64 KB (2^(FLI 9 + SLI 3 + 4)); 2000 elements are fine. Built with `-DMRBC_ALLOC_FLI_BIT_WIDTH=15`
(size classes up to 4 MB, the FLI bitmap is 16 bits) 20000 elements work. The oversize path of calc_index returns
SIZE_FREE_BLOCKS - 1 and the search that follows (`free_blocks[++index]`, FLI(index) = 10) looks to be where it goes
wrong; not investigated further. Workaround in picoruby-vibe-fm: `-DMRBC_ALLOC_FLI_BIT_WIDTH=15` (scripts/build.sh).
