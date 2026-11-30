NEW=r'''// THAI: consonant+vowel/tone combinations that the font has as ready-made glyphs (the dialogue uses these)
static const std::unordered_map<std::u16string, uint16_t> sThaiComposite = {
    { u"\u0E01\u0E31\u0E49", 0x8D5D }, { u"\u0E01\u0E35\u0E48", 0x8D61 }, { u"\u0E02\u0E31\u0E49", 0x8EB6 },
    { u"\u0E02\u0E35\u0E48", 0x8EB8 }, { u"\u0E02\u0E36\u0E49", 0x8EBA }, { u"\u0E02\u0E38\u0E48", 0x8DEB },
    { u"\u0E02\u0E39\u0E48", 0x8DEC }, { u"\u0E04\u0E31\u0E48", 0x8D6C }, { u"\u0E04\u0E38\u0E49", 0x8D72 },
    { u"\u0E04\u0E39\u0E48", 0x8D74 }, { u"\u0E07\u0E31\u0E49", 0x8D41 }, { u"\u0E08\u0E34\u0E49", 0x8C63 },
    { u"\u0E08\u0E34\u0E4B", 0x8C64 }, { u"\u0E08\u0E39\u0E48", 0x8C69 }, { u"\u0E09\u0E35\u0E48", 0x8E4C },
    { u"\u0E09\u0E37\u0E49", 0x8E4F }, { u"\u0E0A\u0E31\u0E48", 0x9441 }, { u"\u0E0A\u0E31\u0E49", 0x8F62 },
    { u"\u0E0A\u0E35\u0E48", 0x9442 }, { u"\u0E0A\u0E37\u0E48", 0x8F66 }, { u"\u0E0B\u0E34\u0E48", 0x8F64 },
    { u"\u0E0B\u0E35\u0E48", 0x8F71 }, { u"\u0E0B\u0E36\u0E48", 0x8F73 }, { u"\u0E14\u0E31\u0E48", 0x8E46 },
    { u"\u0E15\u0E31\u0E49", 0x8E59 }, { u"\u0E15\u0E31\u0E4B", 0x8E5A }, { u"\u0E15\u0E35\u0E49", 0x8E5E },
    { u"\u0E16\u0E31\u0E48", 0x8D7E }, { u"\u0E17\u0E31\u0E48", 0x8E93 }, { u"\u0E17\u0E31\u0E49", 0x8E94 },
    { u"\u0E17\u0E34\u0E49", 0x8E96 }, { u"\u0E17\u0E35\u0E48", 0x8E98 }, { u"\u0E17\u0E38\u0E48", 0x8E9C },
    { u"\u0E18\u0E38\u0E4C", 0x8D4B }, { u"\u0E19\u0E31\u0E48", 0x8F45 }, { u"\u0E19\u0E31\u0E49", 0x8F46 },
    { u"\u0E19\u0E35\u0E49", 0x8F4C }, { u"\u0E19\u0E36\u0E48", 0x8F4E }, { u"\u0E19\u0E38\u0E48", 0x8F53 },
    { u"\u0E1A\u0E34\u0E4A", 0x8E6B }, { u"\u0E1A\u0E35\u0E48", 0x8F41 }, { u"\u0E1A\u0E35\u0E49", 0x8E6D },
    { u"\u0E1B\u0E31\u0E48", 0x8E79 }, { u"\u0E1B\u0E31\u0E4A", 0x8E7B }, { u"\u0E1B\u0E38\u0E48", 0x8E7E },
    { u"\u0E1C\u0E39\u0E49", 0x8DCF }, { u"\u0E1D\u0E31\u0E48", 0x8DD4 }, { u"\u0E1E\u0E35\u0E48", 0x8F83 },
    { u"\u0E1E\u0E36\u0E48", 0x8F84 }, { u"\u0E1E\u0E37\u0E48", 0x8F86 }, { u"\u0E1E\u0E37\u0E49", 0x8F87 },
    { u"\u0E1E\u0E38\u0E48", 0x8F89 }, { u"\u0E1F\u0E37\u0E49", 0x8F91 }, { u"\u0E21\u0E31\u0E48", 0x8DD9 },
    { u"\u0E21\u0E38\u0E48", 0x8DE2 }, { u"\u0E21\u0E39\u0E48", 0x8DE4 }, { u"\u0E22\u0E35\u0E48", 0x8D8C },
    { u"\u0E22\u0E38\u0E48", 0x8D91 }, { u"\u0E22\u0E39\u0E48", 0x8D92 }, { u"\u0E23\u0E31\u0E39", 0x8B4F },
    { u"\u0E23\u0E31\u0E49", 0x8D4F }, { u"\u0E23\u0E35\u0E48", 0x8C4E }, { u"\u0E23\u0E35\u0E4A", 0x8E40 },
    { u"\u0E23\u0E36\u0E48", 0x8D51 }, { u"\u0E23\u0E37\u0E48", 0x8D52 }, { u"\u0E23\u0E38\u0E48", 0x8C52 },
    { u"\u0E23\u0E39\u0E48", 0x8C54 }, { u"\u0E23\u0E39\u0E49", 0x8C55 }, { u"\u0E25\u0E31\u0E48", 0x8D9A },
    { u"\u0E25\u0E34\u0E49", 0x8D9D }, { u"\u0E25\u0E35\u0E48", 0x8D9F }, { u"\u0E25\u0E35\u0E49", 0x8DA0 },
    { u"\u0E25\u0E37\u0E48", 0x8DA3 }, { u"\u0E25\u0E38\u0E48", 0x8DA5 }, { u"\u0E27\u0E38\u0E48", 0x8B4D },
    { u"\u0E2A\u0E31\u0E48", 0x8DB0 }, { u"\u0E2A\u0E34\u0E49", 0x8DB3 }, { u"\u0E2A\u0E35\u0E48", 0x8DB5 },
    { u"\u0E2A\u0E37\u0E48", 0x8DB8 }, { u"\u0E2A\u0E37\u0E49", 0x8DB9 }, { u"\u0E2A\u0E38\u0E49", 0x8DA6 },
    { u"\u0E2A\u0E39\u0E48", 0x8DBC }, { u"\u0E2A\u0E39\u0E49", 0x8DBD }, { u"\u0E2B\u0E35\u0E48", 0x8EAC },
    { u"\u0E2B\u0E38\u0E48", 0x8EB0 }, { u"\u0E2D\u0E31\u0E49", 0x8C71 }, { u"\u0E2D\u0E37\u0E48", 0x8C76 },
    { u"\u0E2D\u0E38\u0E48", 0x8C78 }, { u"\u0E2D\u0E38\u0E49", 0x8C79 }, { u"\u0E2D\u0E39\u0E49", 0x8C7B },
    { u"\u0E01\u0E31", 0x8D5C }, { u"\u0E01\u0E34", 0x8D5E }, { u"\u0E01\u0E35", 0x8D60 },
    { u"\u0E01\u0E37", 0x8D63 }, { u"\u0E01\u0E38", 0x9440 }, { u"\u0E01\u0E39", 0x8D64 },
    { u"\u0E01\u0E47", 0x8D65 }, { u"\u0E01\u0E48", 0x8D66 }, { u"\u0E01\u0E49", 0x8D67 },
    { u"\u0E01\u0E4C", 0x8D68 }, { u"\u0E02\u0E31", 0x8EB5 }, { u"\u0E02\u0E34", 0x8DE9 },
    { u"\u0E02\u0E35", 0x8EB7 }, { u"\u0E02\u0E37", 0x8EBB }, { u"\u0E02\u0E38", 0x8DEA },
    { u"\u0E02\u0E47", 0x8EBC }, { u"\u0E02\u0E48", 0x8DED }, { u"\u0E02\u0E49", 0x8EBD },
    { u"\u0E02\u0E4C", 0x8DEE }, { u"\u0E02\u0E4D", 0x8DEF }, { u"\u0E04\u0E31", 0x8D6B },
    { u"\u0E04\u0E34", 0x8D6D }, { u"\u0E04\u0E35", 0x8D6E }, { u"\u0E04\u0E36", 0x8D6F },
    { u"\u0E04\u0E37", 0x8D70 }, { u"\u0E04\u0E38", 0x8D71 }, { u"\u0E04\u0E39", 0x8D73 },
    { u"\u0E04\u0E48", 0x8D75 }, { u"\u0E04\u0E49", 0x8D76 }, { u"\u0E04\u0E4C", 0x8D77 },
    { u"\u0E06\u0E48", 0x8EBF }, { u"\u0E07\u0E31", 0x8D40 }, { u"\u0E07\u0E34", 0x8C42 },
    { u"\u0E07\u0E37", 0x8C44 }, { u"\u0E07\u0E38", 0x8B42 }, { u"\u0E07\u0E48", 0x8B43 },
    { u"\u0E07\u0E49", 0x8B44 }, { u"\u0E07\u0E4D", 0x8B45 }, { u"\u0E08\u0E31", 0x8D79 },
    { u"\u0E08\u0E34", 0x8C62 }, { u"\u0E08\u0E35", 0x8C65 }, { u"\u0E08\u0E36", 0x8D7A },
    { u"\u0E08\u0E37", 0x8C66 }, { u"\u0E08\u0E38", 0x8C67 }, { u"\u0E08\u0E39", 0x8C68 },
    { u"\u0E08\u0E47", 0x8C6A }, { u"\u0E08\u0E48", 0x8C6B }, { u"\u0E08\u0E49", 0x8C6C },
    { u"\u0E08\u0E4A", 0x8D7B }, { u"\u0E08\u0E4D", 0x8C6E }, { u"\u0E09\u0E31", 0x8E8C },
    { u"\u0E09\u0E35", 0x8E8D }, { u"\u0E0A\u0E31", 0x8F61 }, { u"\u0E0A\u0E34", 0x8F63 },
    { u"\u0E0A\u0E35", 0x8F65 }, { u"\u0E0A\u0E38", 0x8F68 }, { u"\u0E0A\u0E39", 0x8F69 },
    { u"\u0E0A\u0E47", 0x8F6A }, { u"\u0E0A\u0E48", 0x8F6B }, { u"\u0E0A\u0E49", 0x8F6C },
    { u"\u0E0A\u0E4C", 0x8F6D }, { u"\u0E0B\u0E31", 0x8F6F }, { u"\u0E0B\u0E34", 0x8F70 },
    { u"\u0E0B\u0E36", 0x8F72 }, { u"\u0E0B\u0E38", 0x8F77 }, { u"\u0E0B\u0E39", 0x8F78 },
    { u"\u0E0B\u0E47", 0x8F79 }, { u"\u0E0B\u0E48", 0x8F7A }, { u"\u0E0B\u0E49", 0x8F7B },
    { u"\u0E0D\u0E34", 0x9041 }, { u"\u0E0D\u0E48", 0x9043 }, { u"\u0E0D\u0E49", 0x9044 },
    { u"\u0E0D\u0E4C", 0x9045 }, { u"\u0E0F\u0E34", 0x8E90 }, { u"\u0E10\u0E35", 0x8C49 },
    { u"\u0E13\u0E35", 0x9142 }, { u"\u0E13\u0E4C", 0x9143 }, { u"\u0E14\u0E31", 0x8E45 },
    { u"\u0E14\u0E34", 0x8E47 }, { u"\u0E14\u0E35", 0x8E4A }, { u"\u0E14\u0E36", 0x8E4D },
    { u"\u0E14\u0E38", 0x8E50 }, { u"\u0E14\u0E39", 0x8E51 }, { u"\u0E14\u0E47", 0x8E52 },
    { u"\u0E14\u0E48", 0x8E53 }, { u"\u0E14\u0E49", 0x8E54 }, { u"\u0E14\u0E4C", 0x8E55 },
    { u"\u0E15\u0E31", 0x8E58 }, { u"\u0E15\u0E34", 0x8E5B }, { u"\u0E15\u0E35", 0x8E5D },
    { u"\u0E15\u0E37", 0x8E5F }, { u"\u0E15\u0E38", 0x8E60 }, { u"\u0E15\u0E39", 0x8E61 },
    { u"\u0E15\u0E47", 0x8E62 }, { u"\u0E15\u0E48", 0x8E63 }, { u"\u0E15\u0E49", 0x8E65 },
    { u"\u0E15\u0E4C", 0x8E66 }, { u"\u0E16\u0E31", 0x8D7D }, { u"\u0E16\u0E34", 0x8D80 },
    { u"\u0E16\u0E36", 0x8D82 }, { u"\u0E16\u0E37", 0x8D83 }, { u"\u0E16\u0E38", 0x8D84 },
    { u"\u0E16\u0E39", 0x8D85 }, { u"\u0E16\u0E49", 0x8D86 }, { u"\u0E17\u0E31", 0x8E92 },
    { u"\u0E17\u0E34", 0x8E95 }, { u"\u0E17\u0E35", 0x8E97 }, { u"\u0E17\u0E36", 0x8E99 },
    { u"\u0E17\u0E37", 0x8E9A }, { u"\u0E17\u0E38", 0x8E9B }, { u"\u0E17\u0E39", 0x8E9D },
    { u"\u0E17\u0E48", 0x8E9F }, { u"\u0E17\u0E49", 0x8EA0 }, { u"\u0E17\u0E4C", 0x8EA1 },
    { u"\u0E18\u0E34", 0x8D47 }, { u"\u0E18\u0E35", 0x8D49 }, { u"\u0E18\u0E38", 0x8D4A },
    { u"\u0E18\u0E48", 0x8D4C }, { u"\u0E18\u0E4C", 0x8D4D }, { u"\u0E19\u0E31", 0x8F44 },
    { u"\u0E19\u0E34", 0x8F47 }, { u"\u0E19\u0E35", 0x8F4A }, { u"\u0E19\u0E36", 0x8F4D },
    { u"\u0E19\u0E37", 0x8F4F }, { u"\u0E19\u0E38", 0x8F52 }, { u"\u0E19\u0E39", 0x8F54 },
    { u"\u0E19\u0E47", 0x8F55 }, { u"\u0E19\u0E48", 0x8F56 }, { u"\u0E19\u0E49", 0x8F57 },
    { u"\u0E19\u0E4C", 0x8F59 }, { u"\u0E19\u0E4D", 0x8F5A }, { u"\u0E1A\u0E31", 0x8E69 },
    { u"\u0E1A\u0E34", 0x8E6A }, { u"\u0E1A\u0E35", 0x8E6C }, { u"\u0E1A\u0E37", 0x8E6E },
    { u"\u0E1A\u0E38", 0x8E6F }, { u"\u0E1A\u0E39", 0x8E70 }, { u"\u0E1A\u0E47", 0x8E71 },
    { u"\u0E1A\u0E48", 0x8E72 }, { u"\u0E1A\u0E49", 0x8E73 }, { u"\u0E1A\u0E4C", 0x8E74 },
    { u"\u0E1B\u0E31", 0x8E77 }, { u"\u0E1B\u0E34", 0x8E7A }, { u"\u0E1B\u0E35", 0x8E7C },
    { u"\u0E1B\u0E47", 0x8E80 }, { u"\u0E1B\u0E48", 0x8E81 }, { u"\u0E1B\u0E49", 0x8E82 },
    { u"\u0E1B\u0E4B", 0x8E84 }, { u"\u0E1C\u0E31", 0x8DCA }, { u"\u0E1C\u0E34", 0x8DCB },
    { u"\u0E1C\u0E35", 0x8DCC }, { u"\u0E1C\u0E37", 0x8DCD }, { u"\u0E1C\u0E48", 0x8DD0 },
    { u"\u0E1C\u0E49", 0x8DD1 }, { u"\u0E1D\u0E31", 0x8DD3 }, { u"\u0E1D\u0E35", 0x8EA3 },
    { u"\u0E1D\u0E36", 0x8EA4 }, { u"\u0E1D\u0E48", 0x8DD5 }, { u"\u0E1D\u0E49", 0x8DD6 },
    { u"\u0E1E\u0E31", 0x8F7E }, { u"\u0E1E\u0E34", 0x8F80 }, { u"\u0E1E\u0E35", 0x8F82 },
    { u"\u0E1E\u0E37", 0x8F85 }, { u"\u0E1E\u0E38", 0x8F88 }, { u"\u0E1E\u0E39", 0x8F8A },
    { u"\u0E1E\u0E48", 0x8F8B }, { u"\u0E1E\u0E49", 0x8F8C }, { u"\u0E1F\u0E31", 0x8F8E },
    { u"\u0E1F\u0E34", 0x8F8F }, { u"\u0E1F\u0E38", 0x8F92 }, { u"\u0E1F\u0E49", 0x8F93 },
    { u"\u0E20\u0E31", 0x8EA6 }, { u"\u0E20\u0E39", 0x8EA7 }, { u"\u0E21\u0E31", 0x8DD8 },
    { u"\u0E21\u0E34", 0x8DDB }, { u"\u0E21\u0E35", 0x8DDD }, { u"\u0E21\u0E36", 0x8DDE },
    { u"\u0E21\u0E37", 0x8DDF }, { u"\u0E21\u0E38", 0x8DE1 }, { u"\u0E21\u0E39", 0x8DE3 },
    { u"\u0E21\u0E47", 0x8DE5 }, { u"\u0E21\u0E48", 0x8DE6 }, { u"\u0E21\u0E49", 0x8DE7 },
    { u"\u0E22\u0E31", 0x8D89 }, { u"\u0E22\u0E34", 0x8D8A }, { u"\u0E22\u0E37", 0x8D8D },
    { u"\u0E22\u0E38", 0x8D90 }, { u"\u0E22\u0E39", 0x8DC5 }, { u"\u0E22\u0E47", 0x8D93 },
    { u"\u0E22\u0E48", 0x8D94 }, { u"\u0E22\u0E49", 0x8D95 }, { u"\u0E22\u0E4C", 0x8D96 },
    { u"\u0E23\u0E31", 0x8D4E }, { u"\u0E23\u0E34", 0x8C4B }, { u"\u0E23\u0E35", 0x8C4D },
    { u"\u0E23\u0E36", 0x8D50 }, { u"\u0E23\u0E37", 0x8C4F }, { u"\u0E23\u0E38", 0x8C51 },
    { u"\u0E23\u0E39", 0x8C53 }, { u"\u0E23\u0E47", 0x8C56 }, { u"\u0E23\u0E48", 0x8C57 },
    { u"\u0E23\u0E49", 0x8C59 }, { u"\u0E23\u0E4C", 0x8C5A }, { u"\u0E25\u0E31", 0x8D99 },
    { u"\u0E25\u0E34", 0x8D9B }, { u"\u0E25\u0E35", 0x8D9E }, { u"\u0E25\u0E36", 0x8DA1 },
    { u"\u0E25\u0E37", 0x8DA2 }, { u"\u0E25\u0E38", 0x8DA4 }, { u"\u0E25\u0E39", 0x8DA7 },
    { u"\u0E25\u0E47", 0x8DA8 }, { u"\u0E25\u0E48", 0x8DA9 }, { u"\u0E25\u0E49", 0x8DAA },
    { u"\u0E25\u0E4C", 0x8DAC }, { u"\u0E27\u0E31", 0x8B4B }, { u"\u0E27\u0E34", 0x8C5C },
    { u"\u0E27\u0E35", 0x8C5E }, { u"\u0E27\u0E38", 0x8B4C }, { u"\u0E27\u0E39", 0x8B4E },
    { u"\u0E27\u0E48", 0x8B50 }, { u"\u0E27\u0E49", 0x8B51 }, { u"\u0E27\u0E4C", 0x8C5F },
    { u"\u0E28\u0E31", 0x8E86 }, { u"\u0E28\u0E34", 0x8E87 }, { u"\u0E28\u0E36", 0x8E88 },
    { u"\u0E28\u0E39", 0x8E89 }, { u"\u0E28\u0E4C", 0x8E8A }, { u"\u0E29\u0E31", 0x8F5C },
    { u"\u0E29\u0E4C", 0x8F5D }, { u"\u0E2A\u0E31", 0x8DAF }, { u"\u0E2A\u0E34", 0x8DB1 },
    { u"\u0E2A\u0E35", 0x8DB4 }, { u"\u0E2A\u0E36", 0x8DB6 }, { u"\u0E2A\u0E37", 0x8DB7 },
    { u"\u0E2A\u0E38", 0x8DBA }, { u"\u0E2A\u0E39", 0x8DBB }, { u"\u0E2A\u0E48", 0x8DBE },
    { u"\u0E2A\u0E49", 0x8DBF }, { u"\u0E2A\u0E4C", 0x8DC0 }, { u"\u0E2A\u0E4D", 0x8DC1 },
    { u"\u0E2B\u0E31", 0x8EA9 }, { u"\u0E2B\u0E34", 0x8EAA }, { u"\u0E2B\u0E35", 0x8EAB },
    { u"\u0E2B\u0E36", 0x8EAD }, { u"\u0E2B\u0E37", 0x8EAE }, { u"\u0E2B\u0E38", 0x8EAF },
    { u"\u0E2B\u0E39", 0x8EB1 }, { u"\u0E2B\u0E47", 0x8EB2 }, { u"\u0E2B\u0E48", 0x8EB3 },
    { u"\u0E2B\u0E49", 0x8EB4 }, { u"\u0E2B\u0E4C", 0x8F5E }, { u"\u0E2D\u0E31", 0x8C70 },
    { u"\u0E2D\u0E34", 0x8C72 }, { u"\u0E2D\u0E35", 0x8C74 }, { u"\u0E2D\u0E36", 0x8DC2 },
    { u"\u0E2D\u0E38", 0x8C77 }, { u"\u0E2D\u0E39", 0x8C7A }, { u"\u0E2D\u0E47", 0x8C7C },
    { u"\u0E2D\u0E48", 0x8C7D }, { u"\u0E2D\u0E49", 0x8C7E }, { u"\u0E2D\u0E4A", 0x8DC3 },
    { u"\u0E2D\u0E4D", 0x8C81 }, { u"\u0E2E\u0E37", 0x8C84 }, { u"\u0E2E\u0E38", 0x8C85 },
    { u"\u0E2E\u0E48", 0x8C87 }, { u"\u0E2E\u0E49", 0x8DC6 },
};

static size_t Thai_Utf8ToMessageBuf(const std::string& text, char* buffer, size_t maxSize) {
    // UTF-8 -> UTF-16 (Thai is all in the BMP)
    std::u16string u;
    for (size_t i = 0; i < text.size();) {
        uint32_t cp = static_cast<uint8_t>(text[i]);
        if (cp >= 0xE0 && i + 2 < text.size()) {
            cp = ((cp & 0x0F) << 12) | ((static_cast<uint8_t>(text[i + 1]) & 0x3F) << 6) |
                 (static_cast<uint8_t>(text[i + 2]) & 0x3F);
            i += 3;
        } else if (cp >= 0xC0 && i + 1 < text.size()) {
            cp = ((cp & 0x1F) << 6) | (static_cast<uint8_t>(text[i + 1]) & 0x3F);
            i += 2;
        } else {
            i += 1;
        }
        u.push_back(static_cast<char16_t>(cp));
    }

    std::vector<uint16_t> codes;
    uint32_t prev = 0;
    size_t i = 0;
    while (i < u.size()) {
        uint32_t cp = u[i];
        // 1) ready-made glyph for the longest matching consonant+marks combination
        bool done = false;
        for (size_t len = 3; len >= 2 && !done; len--) {
            if (i + len <= u.size()) {
                auto it = sThaiComposite.find(u.substr(i, len));
                if (it != sThaiComposite.end()) {
                    codes.push_back(it->second);
                    prev = u[i + len - 1];
                    i += len;
                    done = true;
                }
            }
        }
        if (done) {
            continue;
        }
        i++;

        if (cp == '\n') {
            codes.push_back(0x000A); // new line
            prev = cp;
            continue;
        }
        if (cp == '\r') {
            continue;
        }
        if (cp == 0x0E33) { // sara am = nikhahit (overlay) + sara aa
            codes.push_back(0x964D);
            codes.push_back(0x8B52);
            prev = cp;
            continue;
        }
        uint16_t code = 0;
        if (cp >= '0' && cp <= '9') {
            code = static_cast<uint16_t>(0x824F + (cp - '0')); // digits use the normal full-width digit glyphs
        } else {
            auto it = sThaiCharCodes.find(cp);
            if (it == sThaiCharCodes.end()) {
                continue; // unknown character: skipped instead of crashing
            }
            code = it->second;
            // a tone mark above an upper vowel uses the raised tone-mark glyph
            bool upperVowel = (prev == 0x0E31 || prev == 0x0E34 || prev == 0x0E35 || prev == 0x0E36 ||
                               prev == 0x0E37 || prev == 0x0E47);
            if (upperVowel && cp >= 0x0E48 && cp <= 0x0E4C) {
                code = static_cast<uint16_t>(0x964E + (cp - 0x0E48));
            }
        }
        codes.push_back(code);
        prev = cp;
    }
    codes.push_back(0x8170); // end of message

    size_t bytes = std::min(codes.size() * sizeof(uint16_t), maxSize & ~static_cast<size_t>(1));
    memcpy(buffer, codes.data(), bytes);
    return bytes;
}
'''
import re,sys
p='soh/soh/Enhancements/debugger/MessageViewer.cpp'
raw=open(p,'rb').read().decode('utf-8'); crlf='\r\n' in raw; t=raw.replace('\r\n','\n')
new=NEW
m=re.search(r'static size_t Thai_Utf8ToMessageBuf\(.*?\n}\n',t,re.S)
if not m: sys.exit('!! ไม่พบฟังก์ชัน Thai_Utf8ToMessageBuf')
if 'sThaiComposite' in t: sys.exit('เคยแก้แล้ว')
t=t[:m.start()]+new+t[m.end():]
if '#include <string>' not in t: t=t.replace('#include <vector>\n','#include <vector>\n#include <string>\n',1)
if crlf: t=t.replace('\n','\r\n')
open(p,'wb').write(t.encode('utf-8')); print('ok')
