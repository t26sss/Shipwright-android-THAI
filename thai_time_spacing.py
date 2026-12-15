import sys

p = 'soh/src/code/z_message_PAL.c'
s = open(p, encoding='utf-8').read()

if 'ThaiHourAdv' in s:
    print('already applied')
    sys.exit(0)

old = '''                    case 0x8E9E: // time-unit glyph referenced from C code
                        msgCtx->textPosX += 14;
                        break;
'''
new = '''                    case 0x8E9E: // time-unit glyph "ชม." referenced from C code (new glyph is ~15px wide)
                        msgCtx->textPosX += CVarGetInteger(CVAR_ENHANCEMENT("ThaiHourAdv"), 17);
                        break;
                    case 0x95AA: // time-unit glyph "น." referenced from C code (new glyph is ~9px wide)
                        msgCtx->textPosX += CVarGetInteger(CVAR_ENHANCEMENT("ThaiMinuteAdv"), 11);
                        break;
'''
if s.count(old) != 1:
    print('ERROR: target code not found (file changed?)')
    sys.exit(1)

open(p, 'w', encoding='utf-8').write(s.replace(old, new))
print('ok')
