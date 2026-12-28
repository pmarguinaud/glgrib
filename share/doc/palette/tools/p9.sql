-- P9 (2026-12-28) : kind of the stored palettes, broken palettes removed
--   sqlite3 share/glgrib/glGrib.db < share/doc/palette/tools/p9.sql
-- kind : 'gradient' (colours interpolated over the range) or 'classes' (one class per
-- colour, equal intervals of the range); the palettes whose name ends with a number
-- (blue_red_5, grey_7 ...) are sets of colours for that many intervals
ALTER TABLE PALETTES ADD COLUMN kind CHAR (16) NOT NULL DEFAULT 'gradient';
UPDATE PALETTES SET kind = 'classes'
  WHERE (name GLOB '*_[0-9]') OR (name GLOB '*_[0-9][0-9]') OR (name GLOB '*_[0-9][0-9][0-9]');
-- One transparent colour, five transparent colours : they draw nothing
DELETE FROM PALETTES WHERE name IN ('blue_red1_11', 'blue_red1_15');
VACUUM;
