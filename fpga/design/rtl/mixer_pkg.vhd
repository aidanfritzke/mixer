-- EXPLAIN(human) c01
-- mixer_pkg.vhd contains constants, types, subtypes, and functions that will be throughout the rest of the design
--
-- _WIDTH constants are the width in bits of the original prefix word
-- _FRAC constants are the width in bits of decimal value section of the original prefix word 
--      (if _WIDTH is 32 and _FRAC is 26, that 32 bit word will have a sign bit, 5 whole number bits, and 26 fraction bits) aka, Q5.26 comes from: 5 whole-number bits and 26 fraction bits
-- _WIDTH and _FRAC are standardized across modules so samples passed between modules are not truncated
--

library ieee;
use ieee.std_logic_1164.all;
use ieee.numeric_std.all;

package mixer_pkg is

  constant CONV_WIDTH  : positive := 24;
  constant CONV_FRAC   : natural  := 23;
  constant AUDIO_WIDTH : positive := 32;
  constant AUDIO_FRAC  : natural  := 26;
  constant GAIN_WIDTH  : positive := 25;
  constant GAIN_FRAC   : natural  := 20;
  constant COEFF_WIDTH : positive := 25;
  constant COEFF_FRAC  : natural  := 22;
  constant ECHO_WIDTH  : positive := 16;
  constant ECHO_FRAC   : natural  := 15;

  constant FRAME_CYCLES : positive := 2048;

  subtype convSample is signed(CONV_WIDTH - 1 downto 0);
  subtype audioWord  is signed(AUDIO_WIDTH - 1 downto 0);
  subtype gainWord   is signed(GAIN_WIDTH - 1 downto 0);
  subtype coeffWord  is signed(COEFF_WIDTH - 1 downto 0);
  subtype echoWord   is signed(ECHO_WIDTH - 1 downto 0);

  type stereoConv is record
    left  : convSample;
    right : convSample;
  end record;

  type stereoAudio is record
    left  : audioWord;
    right : audioWord;
  end record;

  function fitsIn(x : signed; width : positive) return boolean;
  function satResize(x : signed; width : positive) return signed;
  function roundShift(x : signed; shift : natural; width : positive) return signed;
  function convToAudio(x : convSample) return audioWord;
  function audioToConv(x : audioWord) return convSample;

end package mixer_pkg;

-- EXPLAIN(human) c02
-- 
-- function fitsIn checks whether or not argument 'x' fits in the target width. FALSE if it does not fit (TRUE if width > x'length)
--
-- function satResize checks if a value will exceed the target width when resizing, and if it does, it will assign the largest positive or negative value based on the sign bit of x
--
-- these functions are needed to safely rezise words, because otherwise a +1.5 32 audio sample (5 whole number bits) resized to a 24 bit converter sample(0 whole number bit) would wrap instead of saturate to the highest or lowest value based on its sign
--

package body mixer_pkg is

  function fitsIn(x : signed; width : positive) return boolean is
    variable xVar : signed(x'length - 1 downto 0) := x;
  begin
    if width >= x'length then
      return true;
    end if;
    return resize(resize(xVar, width), x'length) = xVar;
  end function fitsIn;

  function satResize(x : signed; width : positive) return signed is
    variable xVar      : signed(x'length - 1 downto 0) := x;
    variable resultVar : signed(width - 1 downto 0);
  begin
    if fitsIn(xVar, width) then
      resultVar := resize(xVar, width);
    elsif xVar(xVar'left) = '1' then
      resultVar             := (others => '0');
      resultVar(width - 1)  := '1';
    else
      resultVar             := (others => '1');
      resultVar(width - 1)  := '0';
    end if;
    return resultVar;
  end function satResize;

  -- EXPLAIN(human) c03
  --
  -- function roundShift shifts x right by shift, while rounding to the nearest value, providing more accurate shifting with decimal values
  --    if shift = 2, x = 7, the exact answer is 1.75. 7 shifted right by 2 normally gives 1, but here, halfVar is set to 2, xVar is set to 9, and 9 shifted right by 2 gives 2 ~= 1.75 which is better than 1 ~= 1.75
  --
  
  function roundShift(x : signed; shift : natural; width : positive) return signed is
    variable xVar    : signed(x'length downto 0);
    variable halfVar : signed(x'length downto 0) := (others => '0');
  begin
    assert shift < x'length
      report "roundShift: shift must be smaller than the input width"
      severity failure;
    xVar := resize(x, x'length + 1);
    if shift > 0 then
      halfVar(shift - 1) := '1';
      xVar               := xVar + halfVar;
    end if;
    return satResize(shift_right(xVar, shift), width);
  end function roundShift;

  -- EXPLAIN(human) c04
  --
  -- function convToAudio turns 24 bit conv sample into 32 bit audio sample. 
  --      24 bit conv sample resized to 32 bits but still has 23 decimal bits so it is then shifted left by the difference in the decimal bits so the most significant decimal bit from the 24 bit sample ends up in the right spot in the 32 bit sample
  --
  -- function audioToConv turns 32 bit audio samples to 24 bit conv samples using function roundShift to handle the rounding
  --
  
  function convToAudio(x : convSample) return audioWord is
  begin
    return shift_left(resize(x, AUDIO_WIDTH), AUDIO_FRAC - CONV_FRAC);
  end function convToAudio;

  function audioToConv(x : audioWord) return convSample is
  begin
    return roundShift(x, AUDIO_FRAC - CONV_FRAC, CONV_WIDTH);
  end function audioToConv;

end package body mixer_pkg;
