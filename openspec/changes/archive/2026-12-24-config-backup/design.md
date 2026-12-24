# Design

- The file is the config file format. No second format.
- The preview parses the file once and confirm writes that parsed result, so a
  file that changes in between has no effect.
- Start at login keeps its current value.
- Custom destinations, link rewrites (`substitutions`) and shell entries left
  out are all named before confirming. Network paths are refused outright.
