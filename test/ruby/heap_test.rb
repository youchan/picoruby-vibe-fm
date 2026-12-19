# Heap test: 20000 strings in one array (the array alone grows past 64 KB) in the 4 MB VM heap.
# sh scripts/build.sh test/ruby/heap_test.rb
a = []
20000.times { |i| a << "string number #{i}" }
puts "20000 strings: #{a.size} #{a[19999]}"
