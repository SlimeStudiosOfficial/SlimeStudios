import re, sys
from pathlib import Path

def patch(source):
    # Mask comments, keeping character offsets unchanged.
    clean = re.sub(r'//[^\n]*|/\*[\s\S]*?\*/', lambda m: ' '*len(m.group()), source)
    names = {'deviceSelector', 'deviceSelectorComponent', 'AudioDeviceSelectorComponent'}
    names.update(re.findall(r'\bAudioDeviceSelectorComponent\s+(\w+)\b', clean))
    pattern = r'\b(?:' + '|'.join(sorted(names)) + r'|make_unique\s*<\s*(?:juce::)?AudioDeviceSelectorComponent\s*>)\s*([({])'
    candidates = set()
    for m in re.finditer(pattern, clean):
        stack, start, args = [m.group(1)], m.end(), []
        for i in range(start, len(clean)):
            c = clean[i]
            if c in '([{': stack.append(c)
            elif c in ')]}':
                if not stack or stack[-1] != {')':'(', ']':'[', '}':'{'}[c]: break
                stack.pop()
                if not stack:
                    args.append((start, i)); break
            elif c == ',' and len(stack) == 1:
                args.append((start, i)); start = i+1
        if stack or len(args) != 9: continue
        a,b = args[7]
        value = clean[a:b].strip()
        if value not in ('true','false'): continue
        offset = clean[a:b].find(value)
        candidates.add((a+offset, a+offset+len(value)))
    if len(candidates) != 1:
        lines = source.splitlines()
        for i,line in enumerate(lines):
            if 'AudioDeviceSelectorComponent' in line or re.search(r'\bdeviceSelector\s*[(\{]', line):
                print('\n'.join(f'{j+1}: {lines[j]}' for j in range(max(0,i-2),min(len(lines),i+16))))
        raise RuntimeError(f'Expected one 9-argument selector constructor, found {len(candidates)}; nothing changed.')
    a,b = candidates.pop()
    return source[:a]+'false'+source[b:]

if __name__ == '__main__':
    paths = list((Path(sys.argv[1])/'modules'/'juce_audio_plugin_client').rglob('juce_StandaloneFilterWindow.h'))
    if len(paths) != 1:
        raise RuntimeError('Cannot locate JUCE standalone settings header uniquely.')
    p = paths[0]
    before = p.read_text(encoding='utf-8')
    after = patch(before)
    if before != after: p.write_text(after,encoding='utf-8')
    print('Pure Brutality: individual input/output channels enabled.')
