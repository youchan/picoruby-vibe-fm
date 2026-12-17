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
