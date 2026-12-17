-- Keep the Markdown readable while allowing long C++ identifiers to wrap in PDF.
local function tex_escape(text)
  local replacements = {
    ['\\'] = '\\textbackslash{}', ['{'] = '\\{', ['}'] = '\\}',
    ['%'] = '\\%', ['&'] = '\\&', ['#'] = '\\#', ['$'] = '\\$',
    ['_'] = '\\_', ['^'] = '\\textasciicircum{}', ['~'] = '\\textasciitilde{}'
  }
  return (text:gsub('[\\{}%%&#$_%^~]', replacements))
end

function Code(code)
  if FORMAT:match('latex') then
    return pandoc.RawInline('latex', '\\texttt{\\seqsplit{' .. tex_escape(code.text) .. '}}')
  end
end

function Image(image)
  if FORMAT:match('latex') then
    local pdf = image.src:gsub('%.png$', '.pdf')
    local file = pdf ~= image.src and io.open(pdf, 'rb')
    if file then
      file:close()
      image.src = pdf
    end
    local height = image.attributes.height or '205mm'
    local wide = image.src:match('/factory_method%.') or
      image.src:match('/chain_of_responsibility%.') or
      image.src:match('/strategy%.') or
      image.src:match('/Sequence%-observer%.')
    local width = wide and '180mm' or '\\linewidth'
    local graphic = '\\includegraphics[width=' .. width .. ',height=' .. height ..
      ',keepaspectratio]{' .. image.src .. '}'
    if wide then
      -- Wide UML figures use 15 mm side margins; body text retains the template margins.
      graphic = '\\makebox[\\linewidth][c]{' .. graphic .. '}'
    end
    return pandoc.RawInline('latex',
      graphic)
  end
  return image
end

function CodeBlock(block)
  if FORMAT:match('latex') then
    return {
      pandoc.RawBlock('latex', '\\begin{samepage}'),
      block,
      pandoc.RawBlock('latex', '\\end{samepage}')
    }
  end
end

function Table(tbl)
  if FORMAT:match('latex') and #tbl.colspecs == 3 then
    tbl.colspecs = {
      {pandoc.AlignLeft, 0.18},
      {pandoc.AlignLeft, 0.41},
      {pandoc.AlignLeft, 0.41}
    }
    return {
      pandoc.RawBlock('latex', '\\begingroup\\small\\setlength{\\tabcolsep}{4pt}\\renewcommand{\\arraystretch}{1.2}'),
      tbl,
      pandoc.RawBlock('latex', '\\endgroup')
    }
  end
end
