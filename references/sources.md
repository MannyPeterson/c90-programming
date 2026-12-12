# Sources

The documents this skill was built from, for checking a rule's exact
wording or going deeper. The skill paraphrases; it does not reproduce
these texts. Several are copyrighted (MISRA C, the ISO standards, CERT C
with its own license terms); consult the originals you are licensed to
use.

## Language definition
* **ANSI X3.159-1989 / FIPS PUB 160** (the C89 standard, NIST
  publication): https://nvlpubs.nist.gov/nistpubs/Legacy/FIPS/fipspub160.pdf
* **C89 draft, HTML** (searchable text of the standard, ANSI numbering):
  https://port70.net/~nsz/c/c89/c89-draft.html
* **ISO/IEC 9899:1990** (C90): https://www.iso.org/standard/17782.html
* **C90 Technical Corrigendum 1 and 2**:
  https://www.open-std.org/jtc1/sc22/wg14/www/docs/tc1.htm,
  https://www.open-std.org/jtc1/sc22/wg14/www/docs/tc2.htm
* **C90 defect reports (clarification requests)**:
  https://www.open-std.org/jtc1/sc22/wg14/www/docs/c90_drs.html
* **Rationale for the ANSI C standard** (why each rule exists):
  https://www.open-std.org/JTC1/SC22/WG14/www/C89Rationale.pdf (HTML:
  https://www.lysator.liu.se/c/rat/title.html)
* **WG14** (C standards committee): https://www.open-std.org/JTC1/SC22/WG14/
* **c-language.org** (community site with links to every revision):
  https://www.c-language.org/
* **Understanding Effective Type Aliasing in C** (WG14 N3519):
  https://www.open-std.org/jtc1/sc22/wg14/www/docs/n3519.pdf

## Coding standards
* **SEI CERT C Coding Standard, 2016 Edition** (rules; the wiki adds
  recommendations): https://cmu-sei.github.io/secure-coding-standards/sei-cert-c-coding-standard/
* **MISRA C:2012, Third Edition, First Revision** (February 2019;
  licensed copy): https://misra.org.uk/
* **ISO/IEC TS 17961 C Secure Coding Rules**, draft N1718 (2013):
  https://www.open-std.org/jtc1/sc22/wg14/www/docs/n1718.pdf, and its
  Technical Corrigendum 1, N2010:
  https://www.open-std.org/jtc1/sc22/wg14/www/docs/n2010.htm
* **The Power of 10: Rules for Developing Safety-Critical Code**, Gerard
  J. Holzmann, IEEE Computer, June 2006:
  https://web.eecs.umich.edu/~imarkov/10rules.pdf
* **Linux kernel coding style (v4.10)**:
  https://www.kernel.org/doc/html/v4.10/process/coding-style.html

## Further reading (practice)
* comp.lang.c FAQ: https://c-faq.com/
* Writing Bug-Free C Code (Jerry Jongerius, 1995, free online):
  https://www.duckware.com/bugfreec
* Dependable C (portable C subset): https://dependablec.org/
* #ifdef Considered Harmful (Spencer & Collyer):
  https://doc.cat-v.org/henry_spencer/ifdef_considered_harmful.pdf
* Pre-defined compiler macros: https://github.com/cpredef/predef
* Undefined behavior and the Sledgehammer Principle:
  https://thephd.dev/c-undefined-behavior-and-the-sledgehammer-guideline
* GOTOphobia considered harmful: https://jorenar.com/gotophobia-harmful

## Usage data
* Topic frequencies used to check coverage came from the
  Mxode/StackOverflow-QA-C-Language-40k dataset (CC BY-SA 4.0,
  https://huggingface.co/datasets/Mxode/StackOverflow-QA-C-Language-40k).
  No text from it is included in this skill.

## Tools
* Uncrustify (source formatter; `assets/uncrustify.cfg` is written for
  0.82.0): https://github.com/uncrustify/uncrustify
* cppcheck: https://cppcheck.sourceforge.io/
