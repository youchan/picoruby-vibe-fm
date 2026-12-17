# Scheduler test: sleep_ms must follow the audio timeline, and a busy loop must not stop drawing.
# sh scripts/build.sh test/ruby/sched_test.rb
puts "Hello from PicoRuby"
i = 0
6.times do
  puts "tick #{i}"
  i += 1
  sleep_ms 500
end
puts "busy loop from here"
loop { i += 1 }
