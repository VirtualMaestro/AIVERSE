# Diagnostics: log how many elements every UI document has and which parents hold the most children.
p = 'third_party/rmlui/Source/Core/Context.cpp'
s = open(p, encoding='utf-8').read()
a = '\troot->Update(density_independent_pixel_ratio, Vector2f(dimensions));\n'
assert s.count(a) == 1
s = s.replace(a, a + r'''
	{
		static int updates = 0;
		if (++updates % 600 == 0)
		{
			struct Walk {
				int total = 0, hidden = 0;
				Vector<std::pair<int, String>> big;
				void run(Element* e, bool off)
				{
					off = off || e->GetComputedValues().display() == Style::Display::None;
					++total;
					hidden += off;
					const int n = e->GetNumChildren(true);
					if (n > 12)
						big.emplace_back(n, (off ? "hidden " : "shown ") + e->GetAddress(false, false) + " > " + e->GetChild(n / 2)->GetAddress(false, false));
					for (int i = 0; i < n; i++)
						run(e->GetChild(i), off);
				}
			};
			for (int i = 0; i < root->GetNumChildren(true); ++i)
			{
				Walk w;
				w.run(root->GetChild(i), false);
				ElementDocument* doc = root->GetChild(i)->GetOwnerDocument();
				__android_log_print(ANDROID_LOG_INFO, "RMLCOUNT", "update %d doc %s total %d hidden %d", updates, doc ? doc->GetSourceURL().c_str() : "?", w.total, w.hidden);
				std::sort(w.big.begin(), w.big.end(), [](const auto& x, const auto& y) { return x.first > y.first; });
				for (size_t k = 0; k < w.big.size() && k < 12; k++)
					__android_log_print(ANDROID_LOG_INFO, "RMLCOUNT", "   %d %s", w.big[k].first, w.big[k].second.c_str());
			}
		}
	}
''')
i = s.index('#include ')
s = s[:i] + '#include <android/log.h>\n#include <algorithm>\n' + s[i:]
open(p, 'w', encoding='utf-8').write(s)
