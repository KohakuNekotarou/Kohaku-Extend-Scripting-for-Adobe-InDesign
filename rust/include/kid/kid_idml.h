/* kid_idml.h - the C entry points of app.kesValidateFile (rust/kid-idml over rust/kid-rng, in kohaku_kes.lib): an IDML, a
   snippet or an InCopy file checked against the schema the running InDesign writes of itself, without being opened.

   The plug-in's KESValidateFile.cpp is the one caller. The answers are kid.h's; paths are UTF-16. */

#ifndef KID_IDML_H
#define KID_IDML_H

#include "kid.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct KidIdmlSchema KidIdmlSchema;

/* Reads the schema app.generateIDMLSchema(folder, false) wrote: IDMarkupLanguage.rnc and what it includes. The folder is not
   needed after it. Never NULL; given back with kid_idml_schema_free. */
KidIdmlSchema* kid_idml_schema(const uint16_t* folder, size_t len);

/* A "yes": one whole number, how many elements the schema has. A "no": why it was not read. */
KidAnswer* kid_idml_schema_ok(const KidIdmlSchema* schema);

/* Checks a file, which is only read. A "yes": two whole numbers - how many lines, how many harmless ones - and as many texts,
   UTF-8, the lines first. No line is no fault found; a file that could not be checked, or not to its end, has a first line that
   begins "not checked". A "no": the file, or the schema, could not be read, and why. It ends within about a minute. */
KidAnswer* kid_idml_check(const KidIdmlSchema* schema, const uint16_t* path, size_t len);

void kid_idml_schema_free(KidIdmlSchema* schema);

#ifdef __cplusplus
}
#endif

#endif /* KID_IDML_H */
