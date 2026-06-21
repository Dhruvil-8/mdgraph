# Code Blocks Test

Real tags: #valid-tag #another_tag

```javascript
// Tags in code should be ignored: #not-a-tag
const x = "#also-not-a-tag";
```

More real tags: #final-tag

Inline code also ignored: `#ignored-tag`

````markdown
# This heading is in a code block
#also-ignored
[[also ignored link]]
````

After the code block: #real-tag-after-fence

Numbers are not tags: #123 #456abc
