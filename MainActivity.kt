package com.mindmesh.app

import android.net.Uri
import android.os.Bundle
import androidx.activity.ComponentActivity
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.compose.setContent
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.LazyListScope
import androidx.compose.foundation.lazy.items
import androidx.compose.foundation.text.KeyboardOptions
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.filled.AccountTree
import androidx.compose.material.icons.filled.AutoAwesome
import androidx.compose.material.icons.filled.Home
import androidx.compose.material.icons.filled.Security
import androidx.compose.material.icons.filled.Storage
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.input.KeyboardType
import androidx.compose.ui.text.input.PasswordVisualTransformation
import androidx.compose.ui.unit.dp
import androidx.lifecycle.viewmodel.compose.viewModel

private val Ink = Color(0xFF08111F)
private val Panel = Color(0xFF142238)
private val Cyan = Color(0xFF57DDEB)
private val Danger = Color(0xFFFF8A80)

class MainActivity : ComponentActivity() {
    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        setContent {
            MaterialTheme(colorScheme = darkColorScheme(primary = Cyan, background = Ink, surface = Panel)) {
                MindMeshApp(viewModel())
            }
        }
    }
}

@Composable
private fun MindMeshApp(vm: MindMeshViewModel) {
    var tab by rememberSaveable { mutableStateOf("Home") }
    Scaffold(containerColor = Ink, bottomBar = {
        NavigationBar(containerColor = Panel) {
            listOf(
                "Home" to Icons.Default.Home, "Knowledge" to Icons.Default.Storage,
                "Graph" to Icons.Default.AccountTree, "Reasoning" to Icons.Default.AutoAwesome,
                "Security" to Icons.Default.Security,
            ).forEach { (name, icon) ->
                NavigationBarItem(selected = tab == name, onClick = { tab = name },
                    icon = { Icon(icon, contentDescription = name) }, label = { Text(name, maxLines = 1) })
            }
        }
    }) { padding ->
        Column(Modifier.fillMaxSize().padding(padding).padding(horizontal = 16.dp)) {
            Text("MINDMESH", Modifier.padding(top = 12.dp), style = MaterialTheme.typography.headlineMedium, fontWeight = FontWeight.ExtraBold, color = Color.White)
            Text(vm.message, color = Color.LightGray, style = MaterialTheme.typography.bodySmall)
            if (vm.busy) LinearProgressIndicator(Modifier.fillMaxWidth())
            Spacer(Modifier.height(8.dp))
            when (tab) {
                "Home" -> HomeTab(vm) { tab = "Knowledge" }
                "Knowledge" -> KnowledgeTab(vm)
                "Graph" -> GraphTab(vm)
                "Reasoning" -> ReasoningTab(vm)
                else -> SecurityTab(vm)
            }
        }
    }
}

@Composable
private fun Page(content: LazyListScope.() -> Unit) =
    LazyColumn(Modifier.fillMaxSize(), verticalArrangement = Arrangement.spacedBy(8.dp), contentPadding = PaddingValues(bottom = 16.dp), content = content)

@Composable
private fun HomeTab(vm: MindMeshViewModel, onBuild: () -> Unit) = Page {
    item { InfoCard("Entities", vm.graph.entities.size.toString()) }
    item { InfoCard("Relationships", vm.graph.facts.size.toString()) }
    item { InfoCard("Encrypted local workspace", "Your graph stays on this device, encrypted with a key held by Android Keystore.") }
    item { Button(onClick = onBuild, modifier = Modifier.fillMaxWidth()) { Text("Build your knowledge graph") } }
}

@Composable
private fun KnowledgeTab(vm: MindMeshViewModel) {
    var name by rememberSaveable { mutableStateOf("") }
    var type by rememberSaveable { mutableStateOf("Concept") }
    var subject by rememberSaveable { mutableStateOf("") }
    var predicate by rememberSaveable { mutableStateOf("RELATED_TO") }
    var obj by rememberSaveable { mutableStateOf("") }
    var source by rememberSaveable { mutableStateOf("User provided") }
    var editing by remember { mutableStateOf<EntityRow?>(null) }
    var deleting by remember { mutableStateOf<EntityRow?>(null) }
    val enabled = vm.healthy && !vm.busy
    val graph = vm.graph
    val ids = graph.entities.map { it.id }.toSet()

    Page {
        item { SectionTitle("Add entity") }
        item { Field(name, "Entity name") { name = it } }
        item { Field(type, "Type (Person, Organization, Location…)") { type = it } }
        item {
            Button(onClick = { vm.addEntity(name, type); name = "" }, enabled = enabled && name.isNotBlank(), modifier = Modifier.fillMaxWidth()) { Text("Add entity") }
        }
        item { SectionTitle("Add relationship") }
        item { EntityPicker("From", graph, subject) { subject = it } }
        item { Field(predicate, "Relationship (e.g. WORKS_AT)") { predicate = it.uppercase() } }
        item { EntityPicker("To", graph, obj) { obj = it } }
        item { Field(source, "Source / evidence") { source = it } }
        item {
            Button(onClick = { vm.addFact(subject, predicate, obj, source) },
                enabled = enabled && subject in ids && obj in ids && predicate.isNotBlank(),
                modifier = Modifier.fillMaxWidth()) { Text("Add relationship") }
        }
        item { SectionTitle("Entities (${graph.entities.size})") }
        items(graph.entities, key = { it.id }) { e ->
            InfoCard(e.name, e.type) {
                Row {
                    TextButton(onClick = { editing = e }, enabled = enabled) { Text("Edit") }
                    TextButton(onClick = { deleting = e }, enabled = enabled) { Text("Delete", color = Danger) }
                }
            }
        }
    }

    editing?.let { e ->
        var newName by remember(e.id) { mutableStateOf(e.name) }
        var newType by remember(e.id) { mutableStateOf(e.type) }
        AlertDialog(
            onDismissRequest = { editing = null },
            title = { Text("Edit entity") },
            text = { Column { Field(newName, "Name") { newName = it }; Field(newType, "Type") { newType = it } } },
            confirmButton = { TextButton(onClick = { vm.updateEntity(e.id, newName, newType); editing = null }, enabled = newName.isNotBlank()) { Text("Save") } },
            dismissButton = { TextButton(onClick = { editing = null }) { Text("Cancel") } },
        )
    }
    deleting?.let { e ->
        ConfirmDelete("Delete ${e.name}?", "Every relationship attached to it is removed too. This cannot be undone.",
            onDismiss = { deleting = null }) { vm.removeEntity(e.id); deleting = null }
    }
}

@Composable
private fun GraphTab(vm: MindMeshViewModel) {
    var query by rememberSaveable { mutableStateOf("") }
    val graph = vm.graph
    val bySubject = graph.facts.groupBy { it.subject }
    val byObject = graph.facts.groupBy { it.obj }
    val entities = graph.entities.filter { e ->
        e.name.contains(query, true) || e.type.contains(query, true) ||
            (bySubject[e.id].orEmpty() + byObject[e.id].orEmpty()).any { it.predicate.contains(query, true) || it.source.contains(query, true) }
    }
    Page {
        item { Field(query, "Search names, types, relationships, sources") { query = it } }
        if (entities.isEmpty()) item { Text("Nothing to show.", color = Color.LightGray) }
        items(entities, key = { it.id }) { e ->
            val lines = bySubject[e.id].orEmpty().map { "→ ${it.predicate} ${graph.name(it.obj)}" } +
                byObject[e.id].orEmpty().map { "← ${it.predicate} ${graph.name(it.subject)}" }
            InfoCard("${e.name} • ${e.type}", lines.joinToString("\n").ifEmpty { "No relationships" })
        }
    }
}

@Composable
private fun ReasoningTab(vm: MindMeshViewModel) {
    var predicate by rememberSaveable { mutableStateOf("LOCATED_IN") }
    var deleting by remember { mutableStateOf<FactRow?>(null) }
    val graph = vm.graph
    val enabled = vm.healthy && !vm.busy
    val conflicts = graph.facts.filter { it.predicate.equals(predicate.trim(), true) }
        .groupBy { it.subject }.values.filter { group -> group.map { it.obj }.distinct().size > 1 }

    Page {
        item { InfoCard("Explainable inference", "Person WORKS_AT Organization + Organization LOCATED_IN Location ⇒ Person WORKS_IN Location. Inferred results are removed when their premises are deleted.") }
        item { Button(onClick = { vm.infer() }, enabled = enabled, modifier = Modifier.fillMaxWidth()) { Text("Run inference") } }
        item { SectionTitle("Potential conflicts") }
        item { Field(predicate, "Single-value predicate") { predicate = it.uppercase() } }
        if (conflicts.isEmpty()) item { Text("No potential conflicts.", color = Color.LightGray) }
        items(conflicts, key = { "c:" + it.first().id }) { group ->
            InfoCard("${graph.name(group.first().subject)} • ${group.first().predicate}",
                group.joinToString("\n") { "${graph.name(it.obj)} (source: ${it.source})" })
        }
        item { SectionTitle("Relationships (${graph.facts.size})") }
        items(graph.facts, key = { "f:" + it.id }) { f ->
            InfoCard("${graph.name(f.subject)} → ${f.predicate} → ${graph.name(f.obj)}",
                if (f.inferred) "Inferred • ${f.source}" else f.source) {
                TextButton(onClick = { deleting = f }, enabled = enabled) { Text("Delete", color = Danger) }
            }
        }
    }
    deleting?.let { f ->
        ConfirmDelete("Delete relationship?", "Inferences that depend on it are removed too.",
            onDismiss = { deleting = null }) { vm.removeFact(f.id); deleting = null }
    }
}

@Composable
private fun SecurityTab(vm: MindMeshViewModel) {
    var askExport by remember { mutableStateOf(false) }
    var importUri by rememberSaveable { mutableStateOf<String?>(null) }
    val enabled = vm.healthy && !vm.busy
    val create = rememberLauncherForActivityResult(ActivityResultContracts.CreateDocument("application/octet-stream")) { uri ->
        if (uri != null) vm.exportBackup(uri) else vm.exportPassphrase = null
    }
    val open = rememberLauncherForActivityResult(ActivityResultContracts.OpenDocument()) { uri -> importUri = uri?.toString() }

    Page {
        item { InfoCard("Encryption", "The vault uses AES-256-GCM with an Android Keystore key. No Internet permission is requested.") }
        item { InfoCard("Backups", "Uninstalling the app deletes the vault. Export a passphrase-protected backup and keep it somewhere safe.") }
        item { Button(onClick = { askExport = true }, enabled = enabled, modifier = Modifier.fillMaxWidth()) { Text("Export encrypted backup") } }
        item { OutlinedButton(onClick = { open.launch(arrayOf("*/*")) }, enabled = enabled, modifier = Modifier.fillMaxWidth()) { Text("Import backup") } }
        item { InfoCard("Not included", "No app lock, cloud sync or independent security audit.") }
    }

    if (askExport) PassphraseDialog("Protect backup", "At least ${BackupCrypto.MIN_PASSPHRASE} characters. A forgotten passphrase cannot be recovered.",
        confirmTwice = true, onDismiss = { askExport = false }) {
        askExport = false
        vm.exportPassphrase = it
        create.launch("mindmesh-backup.mmb")
    }
    importUri?.let { uri ->
        PassphraseDialog("Replace all data?", "Importing replaces everything currently in the app. Enter the backup passphrase.",
            confirmTwice = false, onDismiss = { importUri = null }) {
            importUri = null
            vm.importBackup(Uri.parse(uri), it)
        }
    }
}

@Composable
private fun PassphraseDialog(title: String, body: String, confirmTwice: Boolean, onDismiss: () -> Unit, onConfirm: (CharArray) -> Unit) {
    var first by remember { mutableStateOf("") }
    var second by remember { mutableStateOf("") }
    val valid = if (confirmTwice) first.length >= BackupCrypto.MIN_PASSPHRASE && first == second else first.isNotEmpty()
    AlertDialog(
        onDismissRequest = onDismiss,
        title = { Text(title) },
        text = {
            Column {
                Text(body)
                Field(first, "Passphrase", secret = true) { first = it }
                if (confirmTwice) Field(second, "Repeat passphrase", secret = true) { second = it }
            }
        },
        confirmButton = { TextButton(onClick = { onConfirm(first.toCharArray()) }, enabled = valid) { Text("Continue") } },
        dismissButton = { TextButton(onClick = onDismiss) { Text("Cancel") } },
    )
}

/** Choose an entity by name instead of typing its internal ID. */
@Composable
private fun EntityPicker(label: String, graph: GraphData, selectedId: String, onSelect: (String) -> Unit) {
    var open by remember { mutableStateOf(false) }
    var query by remember { mutableStateOf("") }
    val chosen = graph.entities.firstOrNull { it.id == selectedId }
    OutlinedButton(onClick = { query = ""; open = true }, enabled = graph.entities.isNotEmpty(), modifier = Modifier.fillMaxWidth()) {
        Text("$label: ${chosen?.let { "${it.name} (${it.type})" } ?: "choose an entity"}")
    }
    if (open) AlertDialog(
        onDismissRequest = { open = false },
        title = { Text(label) },
        text = {
            Column {
                Field(query, "Search") { query = it }
                LazyColumn(Modifier.heightIn(max = 300.dp)) {
                    items(graph.entities.filter { it.name.contains(query, true) || it.type.contains(query, true) }, key = { it.id }) { e ->
                        Text("${e.name} (${e.type})", Modifier.fillMaxWidth().clickable { onSelect(e.id); open = false }.padding(vertical = 14.dp))
                    }
                }
            }
        },
        confirmButton = { TextButton(onClick = { open = false }) { Text("Close") } },
    )
}

@Composable
private fun ConfirmDelete(title: String, body: String, onDismiss: () -> Unit, onConfirm: () -> Unit) = AlertDialog(
    onDismissRequest = onDismiss,
    title = { Text(title) },
    text = { Text(body) },
    confirmButton = { TextButton(onClick = onConfirm) { Text("Delete", color = Danger) } },
    dismissButton = { TextButton(onClick = onDismiss) { Text("Cancel") } },
)

@Composable
private fun Field(value: String, label: String, secret: Boolean = false, onChange: (String) -> Unit) = OutlinedTextField(
    value = value,
    onValueChange = onChange,
    label = { Text(label) },
    singleLine = true,
    visualTransformation = if (secret) PasswordVisualTransformation() else androidx.compose.ui.text.input.VisualTransformation.None,
    keyboardOptions = if (secret) KeyboardOptions(keyboardType = KeyboardType.Password) else KeyboardOptions.Default,
    modifier = Modifier.fillMaxWidth(),
)

@Composable
private fun SectionTitle(text: String) = Text(text, color = Cyan, fontWeight = FontWeight.SemiBold)

@Composable
private fun InfoCard(title: String, body: String, actions: @Composable () -> Unit = {}) {
    Card(Modifier.fillMaxWidth(), colors = CardDefaults.cardColors(containerColor = Panel)) {
        Column(Modifier.padding(14.dp)) {
            Text(title, color = Cyan, fontWeight = FontWeight.SemiBold)
            Text(body, color = Color.LightGray, style = MaterialTheme.typography.bodySmall)
            actions()
        }
    }
}
