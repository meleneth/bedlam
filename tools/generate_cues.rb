# frozen_string_literal: true

require "fileutils"
require "tempfile"

module Bedlam
  WAVES = %i[sine triangle saw square white pink].freeze
  IDENTIFIER = /\A[a-z][a-z0-9_]*\z/
  class Catalog
    attr_reader :recipes

    def initialize
      @recipes = []
    end

    def sound(name, category:, duration_ms:, variants: 1, seed: 1, variation: 0.0, &block)
      id = identifier(name)
      category = identifier(category)
      raise ArgumentError, "duplicate sound #{id}" if @recipes.any? { |r| r[:id] == id }
      recipe = {id: id, category: category, duration_ms: integer(duration_ms, 1..10_000),
                variants: integer(variants, 1..32), seed: integer(seed, 0..0xffffffff),
                variation: number(variation, 0.0..0.25), layers: []}
      raise ArgumentError, "sound requires layers" unless block
      LayerBuilder.new(recipe).instance_eval(&block)
      raise ArgumentError, "sound #{id} must contain 1..32 layers" unless (1..32).cover?(recipe[:layers].size)
      @recipes << recipe
    end

    def identifier(value)
      name = value.to_s
      raise ArgumentError, "invalid identifier #{name.inspect}" unless IDENTIFIER.match?(name)
      name
    end

    def integer(value, range)
      raise ArgumentError, "invalid integer #{value.inspect}; expected #{range}" unless value.is_a?(Integer) && range.cover?(value)
      value
    end

    def number(value, range)
      raise ArgumentError, "invalid number #{value.inspect}; expected #{range}" unless value.is_a?(Numeric) && value.real? && value.finite? && range.cover?(value)
      value.to_f
    end

    def compile
      raise ArgumentError, "empty catalog" if recipes.empty?
      lines = ["#pragma once", "#include <array>", '#include "bedlam/audio.hpp"', "namespace generated::cues {"]
      recipes.each_with_index do |recipe, index|
        lines << "inline constexpr std::array<bedlam::Layer, #{recipe[:layers].size}> layers_#{index}{{"
        recipe[:layers].each do |layer|
          wave, *fields = layer
          lines << "    {bedlam::Wave::#{wave}, #{fields.join(', ')}},"
        end
        lines << "}};"
      end
      lines << "inline constexpr std::array<bedlam::Recipe, #{recipes.size}> recipes{{"
      recipes.each_with_index do |recipe, index|
        lines << "    {\"#{recipe[:id]}\", \"#{recipe[:category]}\", #{recipe[:duration_ms]}, #{recipe[:variants]}, #{recipe[:seed]}U, #{recipe[:variation]}, layers_#{index}},"
      end
      lines << "}};"
      lines << "}"
      lines.join("\n") + "\n"
    end

    class LayerBuilder
      def initialize(recipe)
        @recipe = recipe
        @validator = Catalog.new
      end

      def layer(wave, duration_ms:, offset_ms: 0, attack_ms: 2, release_ms: 20,
                from_hz: 440.0, to_hz: from_hz, gain: 0.5, lowpass_hz: 0.0,
                drive: 0.0, fm_hz: 0.0, fm_index: 0.0)
        raise ArgumentError, "unknown oscillator #{wave.inspect}" unless WAVES.include?(wave)
        raise ArgumentError, "FM currently requires a sine carrier" if fm_index != 0 && wave != :sine
        offset = @validator.integer(offset_ms, 0...@recipe[:duration_ms])
        duration = @validator.integer(duration_ms, 2..(@recipe[:duration_ms] - offset))
        attack = @validator.integer(attack_ms, 1...duration)
        release = @validator.integer(release_ms, 1..(duration - attack))
        numbers = [[from_hz, 1.0..20_000.0], [to_hz, 1.0..20_000.0], [gain, 0.0..2.0],
                   [lowpass_hz, 0.0..20_000.0], [drive, 0.0..10.0],
                   [fm_hz, 0.0..20_000.0], [fm_index, 0.0..10.0]].map do |value, range|
          @validator.number(value, range)
        end
        @recipe[:layers] << [wave, offset, duration, attack, release, *numbers]
      end
    end
  end

  def self.compile(input)
    catalog = Catalog.new
    catalog.instance_eval(File.read(input), input, 1)
    catalog.compile
  end

  def self.write(input, output)
    bytes = compile(input)
    return if File.file?(output) && File.binread(output) == bytes
    FileUtils.mkdir_p(File.dirname(output))
    Tempfile.create("generated", File.dirname(output)) do |file|
      file.write(bytes)
      file.flush
      File.rename(file.path, output)
    end
  end
end

if $PROGRAM_NAME == __FILE__
  abort "usage: generator INPUT OUTPUT" unless ARGV.length == 2
  begin
    Bedlam.write(*ARGV)
  rescue ArgumentError, SyntaxError, SystemCallError => error
    abort "bedlam compiler: #{error.message}"
  end
end
