# frozen_string_literal: true

require_relative "../tools/generate_cues"
require "tmpdir"

def assert(condition, message)
  raise message unless condition
end

def rejects(text)
  catalog = Bedlam::Catalog.new
  catalog.instance_eval(text)
  catalog.compile
  raise "expected ArgumentError"
rescue ArgumentError
  nil
end

input = File.expand_path("../content/cues.rb", __dir__)
assert(Bedlam.compile(input) == Bedlam.compile(input), "unstable compiler output")
Dir.mktmpdir do |dir|
  output = File.join(dir, "generated", "cues.hpp")
  Bedlam.write(input, output)
  before = File.stat(output).mtime
  Bedlam.write(input, output)
  assert(File.stat(output).mtime == before, "rewrote identical output")
  assert(File.binread(output) == Bedlam.compile(input), "output mismatch")
end
rejects("sound :x, category: :y, duration_ms: 10 do; end")
rejects("sound :x, category: :y, duration_ms: 10 do; layer :triangle, duration_ms: 12; end")
rejects("sound :x, category: :y, duration_ms: 100 do; layer :bogus, duration_ms: 60; end")
rejects("sound :x, category: :y, duration_ms: 100 do; layer :sine, duration_ms: 60, gain: Float::NAN; end")
rejects("sound :x, category: :y, duration_ms: 100 do; layer :sine, duration_ms: 60; end; sound :x, category: :y, duration_ms: 100 do; layer :sine, duration_ms: 60; end")
puts "PASS: compiler determinism, atomic output and invalid recipe diagnostics"
