/* Convert matlab variables to Perl values. This is the part that needs Perl; it
   uses convert_matvar_pdl.c. As there, functions that can fail return NULL for
   success, else an error message, so that only XS code calls barf. */

static char *matvar_to_sv(pTHX_ matvar_t *matvar, int onedr, SV **sv);

/* Values inside a struct or cell that can't be represented become undef with
   a warning, so that they don't prevent reading the rest. */
static SV *matvar_inner_to_sv(pTHX_ matvar_t *matvar, int onedr, const char *label) {
  SV *sv;
  char *err = matvar_to_sv(aTHX_ matvar, onedr, &sv);
  if (!err) return sv;
  warn("PDL::IO::Matlab: using undef for %s: %s", label, err);
  return newSV(0);
}

/* one row: string; several rows: reference to an array of strings */
static char *matvar_char_to_sv(pTHX_ const matvar_t *matvar, SV **sv) {
  size_t i, nchars, rows, nelem = matvar_nelem(matvar);
  uint32_t *chars;
  char *buf, *err;
  AV *av;
  if (nelem == 0 || !matvar->data) {
    *sv = newSVpvn("", 0);
    return NULL;
  }
  if ((err = matvar_to_chars(matvar, &chars, &nchars))) return err;
  rows = matvar->dims[0];
  buf = malloc(4 * (nelem / rows));
  if (!buf) {
    free(chars);
    return "matvar_char_to_sv: Out of memory.";
  }
  av = rows > 1 ? newAV() : NULL;
  for (i = 0; i < rows; i++) {
    *sv = newSVpvn(buf, chars_to_utf8(chars, nchars, i, rows, buf));
    sv_utf8_decode(*sv);
    if (av) av_push(av, *sv);
  }
  if (av) *sv = newRV_noinc((SV *)av);
  free(buf);
  free(chars);
  return NULL;
}

static SV *matvar_element_to_sv(pTHX_ matvar_t *matvar, size_t index, int onedr) {
  matvar_t **data = matvar->data;
  HV *hv;
  unsigned i, nfields;
  char * const *names;
  if (matvar->class_type == MAT_C_CELL)
    return matvar_inner_to_sv(aTHX_ data[index], onedr, "cell element");
  hv = newHV();
  nfields = Mat_VarGetNumberOfFields(matvar);
  names = Mat_VarGetStructFieldnames(matvar);
  for (i = 0; i < nfields; i++)
    (void)hv_store(hv, names[i], (I32)strlen(names[i]), matvar_inner_to_sv(aTHX_
      data ? data[index * nfields + i] : NULL, onedr, names[i]), 0);
  return newRV_noinc((SV *)hv);
}

/* nested arrays, so that element (i,j) in Matlab is ->[i-1][j-1] */
static SV *matvar_elements_to_sv(pTHX_ matvar_t *matvar, int axis, size_t offset,
                                 size_t stride, int onedr) {
  AV *av = newAV();
  size_t i;
  for (i = 0; i < matvar->dims[axis]; i++) {
    size_t index = offset + i * stride;
    av_push(av, axis == matvar->rank - 1 ? matvar_element_to_sv(aTHX_ matvar, index, onedr) :
      matvar_elements_to_sv(aTHX_ matvar, axis + 1, index, stride * matvar->dims[axis], onedr));
  }
  return newRV_noinc((SV *)av);
}

/* struct or cell */
static SV *matvar_container_to_sv(pTHX_ matvar_t *matvar, int onedr) {
  size_t i, nelem = matvar_nelem(matvar);
  AV *av;
  if (matvar->class_type == MAT_C_STRUCT && nelem == 1)
    return matvar_element_to_sv(aTHX_ matvar, 0, onedr);
  if (nelem == 0 || (matvar->class_type == MAT_C_CELL && !matvar->data))
    return newRV_noinc((SV *)newAV());
  if (!onedr || matvar->rank != 2 || (matvar->dims[0] != 1 && matvar->dims[1] != 1))
    return matvar_elements_to_sv(aTHX_ matvar, 0, 0, 1, onedr);
  av = newAV();
  for (i = 0; i < nelem; i++)
    av_push(av, matvar_element_to_sv(aTHX_ matvar, i, onedr));
  return newRV_noinc((SV *)av);
}

static char *matvar_to_sv(pTHX_ matvar_t *matvar, int onedr, SV **sv) {
  pdl *p;
  if (matvar_is_empty(matvar)) {
    PDL_Indx dims[2] = {0, 0};
    p = PDL->pdlnew();
    p->datatype = PDL_D;
    PDL->setdims(p, dims, 2);
  }
  else if (matvar->class_type == MAT_C_CHAR)
    return matvar_char_to_sv(aTHX_ matvar, sv);
  else if (matvar->class_type == MAT_C_STRUCT || matvar->class_type == MAT_C_CELL) {
    *sv = matvar_container_to_sv(aTHX_ matvar, onedr);
    return NULL;
  }
  else {
    char *err = matvar_to_pdl(matvar, onedr, &p);
    if (err) return err;
  }
  *sv = newSV(0);
  PDL->SetSV_PDL(*sv, p);
  return NULL;
}
