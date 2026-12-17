puts "Hello from PicoRuby"
puts "RUBY_ENGINE: #{RUBY_ENGINE rescue 'mruby/c'}"
3.times { |i| puts "count #{i}" }
